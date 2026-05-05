"""Tests for the LaunchParam emission, particularly const-local handling.

The bug under regression test: a launch like

    const int dnum = numk * 1024;
    const int inum = dnum;
    dim3 blocksPerGrid((inum + BLOCK_SIZE - 1) / BLOCK_SIZE);
    K<<<blocksPerGrid, threadsPerBlock>>>(dnum);

needs the JSON output to surface two complementary pieces of information:

  1. Use sites keep their source-level identifiers — the grid axis
     subtree must still reference ``inum`` so a downstream consumer can
     anchor its symbolic binding on the original variable name.
  2. A separate ``const_bindings`` slot lists the const locals reachable
     from the launch with their resolved initialisers (e.g.
     ``inum -> numk*1024``), so the consumer can conjoin those equalities
     to the wrapper invariant.

Earlier work substituted const-local DeclRefs in place at use sites — that
erased ``inum`` from the grid expression and broke faial-sync. The
regression checks below would have caught that.
"""
from __future__ import annotations

from _helpers import (
    binding_init_slot,
    const_bindings_by_name,
    find_launch_params,
    run_c_to_json,
    slot_of,
)


def test_const_local_propagation_use_sites_preserve_identifiers():
    """The grid axis must still reference ``inum``; ``inum`` must not be
    substituted away at the use site (the original regression)."""
    doc = run_c_to_json("const_local_propagation.cu")
    [lp] = find_launch_params(doc)

    grid = slot_of(lp["grid"])
    pc = slot_of(lp.get("path_condition"))

    assert "inum" in grid.refs, "inum must remain a DeclRef in the grid axis"
    assert grid.refs == {"inum"}
    assert "256" in grid.ints

    # iterations is a const local, but it's referenced at a *use* site
    # (the loop-cond conjunct). The use-site identifier must survive.
    assert "iterations" in pc.refs
    assert pc.refs == {"i", "iterations"}


def test_const_local_propagation_args_resolve_via_substitution():
    """Top-level kernel-arg DeclRefs go through emitResolvedExprBody's
    const-local substitution. ``dnum`` becomes ``numk * 1024``."""
    doc = run_c_to_json("const_local_propagation.cu")
    [lp] = find_launch_params(doc)

    args = slot_of(lp.get("args"))

    assert args.refs == {"numk"}, (
        "dnum should resolve to its init; numk is the only irreducible free var"
    )
    assert "1024" in args.ints
    assert "dnum" not in args.refs


def test_const_local_propagation_block_axis_const_folds():
    """``BLOCK_SIZE`` is a macro for ``256``; the block-x slot is a literal."""
    doc = run_c_to_json("const_local_propagation.cu")
    [lp] = find_launch_params(doc)

    block = slot_of(lp["block"])

    assert block.refs == set()
    assert "256" in block.ints


def test_const_local_propagation_emits_all_reachable_bindings():
    """Every const local reachable from the launch via DeclRef-BFS appears
    in ``const_bindings`` with its initialiser resolved."""
    doc = run_c_to_json("const_local_propagation.cu")
    [lp] = find_launch_params(doc)

    bindings = const_bindings_by_name(lp)

    assert set(bindings) == {"dnum", "inum", "iterations"}

    # dnum = numk * 1024
    dnum = binding_init_slot(bindings["dnum"])
    assert dnum.refs == {"numk"}
    assert "1024" in dnum.ints

    # inum = dnum, but emitResolvedExprBody resolves the chain:
    # dnum is itself a const local with init `numk * 1024`, so inum's
    # init slot ends up showing numk * 1024.
    inum = binding_init_slot(bindings["inum"])
    assert inum.refs == {"numk"}
    assert "1024" in inum.ints

    # iterations = numk + 1
    iterations = binding_init_slot(bindings["iterations"])
    assert iterations.refs == {"numk"}
    assert "1" in iterations.ints


def test_const_local_propagation_binding_metadata():
    """Each binding carries its source-level name and a const-qualified type."""
    doc = run_c_to_json("const_local_propagation.cu")
    [lp] = find_launch_params(doc)

    bindings = const_bindings_by_name(lp)

    for name, b in bindings.items():
        assert b["kind"] == "ConstBinding"
        assert b["name"] == name
        assert b["type"]["qualType"].startswith("const "), (
            f"{name} should be const-qualified; got {b['type']['qualType']!r}"
        )


def test_no_const_bindings_slot_absent_when_no_const_locals():
    """The slot is suppressed entirely when nothing const reaches the launch."""
    doc = run_c_to_json("no_const_bindings.cu")
    [lp] = find_launch_params(doc)

    assert "const_bindings" not in lp
