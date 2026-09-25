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
    find_kind,
    find_launch_params,
    find_warnings,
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
        assert b["type"].startswith("const "), (
            f"{name} should be const-qualified; got {b['type']!r}"
        )


def test_no_const_bindings_slot_absent_when_no_const_locals():
    """The slot is suppressed entirely when nothing const reaches the launch."""
    doc = run_c_to_json("no_const_bindings.cu")
    [lp] = find_launch_params(doc)

    assert "const_bindings" not in lp


def test_assign_as_init_captures_unique_assignment():
    """Vars declared without an init and assigned once before the launch
    appear as ConstBindings whose init is the assignment's RHS."""
    doc = run_c_to_json("assign_as_init.cu")
    [lp] = find_launch_params(doc)

    bindings = const_bindings_by_name(lp)
    assert "BlockDimX" in bindings
    assert "BlockDimY" in bindings

    bdx = binding_init_slot(bindings["BlockDimX"])
    assert "100" in bdx.ints
    bdy = binding_init_slot(bindings["BlockDimY"])
    assert "1" in bdy.ints


def test_assign_as_init_rejects_unsafe_patterns():
    """Multiple assignments, in-loop assignments, and post-launch
    assignments must NOT yield a binding — value at the launch isn't
    statically determined by a single RHS."""
    doc = run_c_to_json("assign_as_init_reject.cu")
    launches = find_launch_params(doc)
    assert len(launches) == 3
    for lp in launches:
        bindings = const_bindings_by_name(lp)
        for nm in ("X", "Y", "Z"):
            assert nm not in bindings, (
                f"{nm} should not be captured (unsafe assign-as-init pattern)"
            )


def test_loop_carried_var_is_not_folded():
    """A var declared outside a loop and reassigned inside it (on the
    back-edge) holds its initialiser only on the first iteration, so it
    must NOT surface as a const_binding. Vars that stay put — never
    written, or re-declared each iteration inside the loop body — keep
    their bindings. Regression for report.md (egs-cuda `init`)."""
    doc = run_c_to_json("loop_carried_reassign.cu")
    [lp] = find_launch_params(doc)

    bindings = const_bindings_by_name(lp)

    # Loop-carried: reassigned on the back-edge -> dropped.
    assert "carried" not in bindings

    # Declared outside the loop, never written -> kept, init = flag.
    assert "stable" in bindings
    assert "flag" in binding_init_slot(bindings["stable"]).refs

    # Re-declared each iteration inside the loop body -> stable at the
    # launch, kept, init = true (literal 1).
    assert "fresh" in bindings
    assert "1" in binding_init_slot(bindings["fresh"]).ints


def test_file_scope_const_dim3_resolves_axes_and_bindings():
    """File-scope `const dim3 grid(128,128,1)` is recognised by
    resolveDim3 and surfaces literal axes in the grid/block slots.
    File-scope `const int` reachable from the launch lands in
    const_bindings."""
    doc = run_c_to_json("file_scope_const_dim3.cu")
    [lp] = find_launch_params(doc)

    grid = slot_of(lp["grid"])
    block = slot_of(lp["block"])
    assert "128" in grid.ints
    assert "1" in grid.ints
    assert grid.refs == set()
    assert "128" in block.ints
    assert "1" in block.ints
    assert block.refs == set()

    bindings = const_bindings_by_name(lp)
    assert "hs" in bindings
    assert "2" in binding_init_slot(bindings["hs"]).ints


def test_small_struct_ctor_inlining_substitutes_field_access():
    """With ``-launch-params-inline-ctor-fields`` enabled, launch args of
    the form `obj.field` resolve through the ctor's member-init-list:
    `I.start` -> `ifirst + 2`, `I.tpb` -> the template-arg literal 16."""
    doc = run_c_to_json("ctor_member_init.cu", inline_ctor_fields=True)
    [lp] = find_launch_params(doc)

    args = lp["args"]
    # arg0 is I.start, which should now be `ifirst + 2`
    arg0 = slot_of(args[0])
    assert "ifirst" in arg0.refs
    assert "2" in arg0.ints
    # arg1 is I.end -> ilast - 1
    arg1 = slot_of(args[1])
    assert "ilast" in arg1.refs
    assert "1" in arg1.ints
    # arg2 is I.tpb -> the non-type template arg 16 (after const-fold)
    arg2 = slot_of(args[2])
    assert "16" in arg2.ints
    # The block dim built from `dim3 tpb(I.tpb, 1, 1)` should also fold
    # the first axis to 16.
    block = slot_of(lp["block"])
    assert "16" in block.ints


def test_ctor_inlining_disabled_by_default():
    """Without the opt-in flag, launch args remain MemberExpr (so
    downstream tooling that struggles with the resolved form keeps its
    pre-existing behaviour). The struct itself is still in
    const_bindings."""
    doc = run_c_to_json("ctor_member_init.cu")
    [lp] = find_launch_params(doc)

    args = lp["args"]
    arg0 = slot_of(args[0])
    # ifirst should NOT have been substituted in for I.start
    assert "ifirst" not in arg0.refs
    assert "I" in arg0.refs

    # The struct binding is unaffected — it surfaces I = Range<16>(...)
    # regardless of the InlineCtorFields setting.
    bindings = const_bindings_by_name(lp)
    assert "I" in bindings
    init = binding_init_slot(bindings["I"])
    assert "ifirst" in init.refs
    assert "ilast" in init.refs


# ---------------------------------------------------------------------------
# Template launch-wrapper resolution (llama.cpp ggml_cuda_kernel_launch).
#
# A kernel launched indirectly through a function-template wrapper — whose
# only `<<<...>>>` calls a function-pointer parameter and reads its geometry
# from a by-reference struct parameter — is unresolvable at the chevron. It
# must be recovered at each call site instead. See fixtures/launch_wrapper.cu.
# ---------------------------------------------------------------------------


def test_launch_wrapper_resolves_and_suppresses_wrapper_warning():
    """The wrapper's own `<<<...>>>` no longer emits an unresolved-callee
    warning; the two clean call sites resolve to full LaunchParams and the
    mutated call site degrades to a single call-site warning."""
    doc = run_c_to_json("launch_wrapper.cu")
    lps = find_launch_params(doc)
    warns = find_warnings(doc)

    # Two resolvable call sites (const + non-const-clean launch_params).
    hosts = sorted((lp["host_function"]["name"] for lp in lps))
    assert hosts == ["my_kernel_cuda", "my_kernel_cuda_nonconst"]

    # host_function is always the wrapper's caller, never the wrapper itself.
    assert all(lp["host_function"]["name"] != "kernel_launch" for lp in lps)
    assert all(lp["kernel"]["name"] == "my_kernel" for lp in lps)

    # The mutated call site is the only warning, and it points at the call
    # site (not the wrapper body).
    assert len(warns) == 1
    assert warns[0]["reason"] == "unresolved_kernel_callee"
    assert warns[0]["host_function"]["name"] == "my_kernel_cuda_mutated"


def test_launch_wrapper_recovers_geometry_and_args():
    """Each resolved wrapper launch carries the geometry from the struct
    built at the call site and the forwarded kernel arguments."""
    doc = run_c_to_json("launch_wrapper.cu")
    lps = {lp["host_function"]["name"]: lp for lp in find_launch_params(doc)}

    for name in ("my_kernel_cuda", "my_kernel_cuda_nonconst"):
        lp = lps[name]

        # grid = dim3(MIN(MAX_GRID, num_blocks), 1, 1); the scalar->dim3
        # conversion pins y = z = 1, and num_blocks survives as a DeclRef.
        grid = slot_of(lp["grid"])
        assert "num_blocks" in grid.refs, name
        assert "2147483647" in grid.ints, name  # MAX_GRID = 0x7FFFFFFF

        # block = dim3(BLOCK_SIZE, 1, 1) with BLOCK_SIZE = 256.
        block = slot_of(lp["block"])
        assert block.refs == set(), name
        assert "256" in block.ints, name

        # shared_mem folds to 0.
        assert "0" in slot_of(lp["shared_mem"]).ints, name

        # forwarded args are the call-site arguments after the struct.
        args = slot_of(lp["args"])
        assert {"x", "dst", "n"} <= args.refs, name

        # num_blocks is a const local reachable from the launch.
        assert "num_blocks" in const_bindings_by_name(lp)


def test_nttp_in_path_condition_is_well_formed():
    """A launch guarded by a bool non-type template parameter emits a
    path condition free of raw SubstNonTypeTemplateParmExpr nodes: the
    substituted value is inlined instead. Regression for the 1-inner
    SubstNonTypeTemplateParmExpr crash on cpy.cu (faial exit 2)."""
    doc = run_c_to_json("nttp_path_condition.cu")
    lps = find_launch_params(doc)

    # Both instantiations (flag = true / false) launch through the guard.
    assert len(lps) == 2
    for lp in lps:
        # The launch carries the `if (flag)` guard as a path condition...
        assert lp.get("path_condition") is not None
        # ...but the SubstNonTypeTemplateParmExpr wrapper is unwrapped to its
        # concrete replacement (a bool literal), so none survives. A surviving
        # one would carry the wrong inner arity and abort the consumer.
        assert find_kind(lp["path_condition"], "SubstNonTypeTemplateParmExpr") == []
        assert find_kind(lp["path_condition"], "CXXBoolLiteralExpr"), (
            "the guard's substituted bool value should be inlined"
        )


def test_spliced_lambda_keeps_its_closure_class():
    """A lambda spliced into a launch record carries the same closure
    CXXRecordDecl the host function body's copy does.

    The record reaches the dump only through the traverser's per-node
    override, never through ``children()``. Splicing used to recurse over
    ``children()`` alone, so the same LambdaExpr came out with the closure
    class in one place and without it in the other, and a consumer reading
    ``inner[0]`` as the closure record aborted on the spliced copy.
    """
    doc = run_c_to_json("lambda_arg.cu")

    # Two lambdas written, each emitted twice: in its host function body,
    # and spliced into the launch record.
    lambdas = find_kind(doc, "LambdaExpr")
    assert len(lambdas) == 4
    for le in lambdas:
        kinds = [c.get("kind") for c in le.get("inner", [])]
        assert kinds[:1] == ["CXXRecordDecl"], kinds


def test_lambda_reaches_the_launch_record_by_both_routes():
    """The fixture covers both splice paths, so the test above is not
    resting on whichever one happens to fire."""
    doc = run_c_to_json("lambda_arg.cu")
    bound, inline = find_launch_params(doc)

    # Bound to a local: the argument is a DeclRefExpr, and the lambda
    # arrives through the const-binding for `store`.
    assert "store" in const_bindings_by_name(bound)
    assert len(find_kind(bound["const_bindings"], "LambdaExpr")) == 1
    assert find_kind(bound["args"], "LambdaExpr") == []

    # Written at the call site: the lambda arrives through `args`.
    assert const_bindings_by_name(inline) == {}
    assert len(find_kind(inline["args"], "LambdaExpr")) == 1


def _show(e) -> str:
    """A path condition as source, with casts and parens looked through."""
    k = e.get("kind")
    if k == "BinaryOperator":
        a, b = e["inner"]
        return f"({_show(a)} {e['opcode']} {_show(b)})"
    if k == "UnaryOperator":
        return f"{e['opcode']}{_show(e['inner'][0])}"
    if k == "IntegerLiteral":
        return e["value"]
    if k == "DeclRefExpr":
        return e["referencedDecl"]["name"]
    if k in ("ImplicitCastExpr", "ParenExpr"):
        return _show(e["inner"][0])
    return k


def _switch_conditions() -> dict[tuple[str, int], str | None]:
    doc = run_c_to_json("switch_path_condition.cu")
    out = {}
    for lp in find_launch_params(doc):
        key = (lp["host_function"]["name"],
               lp["template_args"][0]["value"])
        pc = lp.get("path_condition")
        out[key] = _show(pc) if pc else None
    return out


def test_a_launch_in_a_switch_carries_its_case():
    """A launch under a case label is reached only when the switch value is
    that label's: the other cases' launch geometries cannot occur there."""
    pcs = _switch_conditions()
    assert pcs[("basic", 1)] == "(l == 1)"
    assert pcs[("basic", 2)] == "(l == 2)"


def test_falling_through_joins_the_earlier_labels():
    pcs = _switch_conditions()
    assert pcs[("fall", 0)] == "(l == 0)"
    assert pcs[("fall", 1)] == "((l == 0) || (l == 1))"
    assert pcs[("fall", 3)] == \
        "((((l == 0) || (l == 1)) || (l == 2)) || (l == 3))"


def test_default_excludes_the_cases_that_cannot_reach_it():
    pcs = _switch_conditions()
    # After a break: every case is closed off.
    assert pcs[("fall", 9)] == \
        "((((l != 0) && (l != 1)) && (l != 2)) && (l != 3))"
    # default written before case 5, which is after it and cannot reach it.
    assert pcs[("dflt", 8)] == "(((l != 1) && (l != 5)) && (l != 6))"
    # case 5 is reached from default too, by falling through.
    assert pcs[("dflt", 5)] == "((l != 1) && (l != 6))"


def test_a_switch_conjoins_with_enclosing_ifs():
    pcs = _switch_conditions()
    assert pcs[("nested", 4)] == "(((m < 9) && (l == 4)) && (m > 0))"


def test_a_label_inside_a_loop_gives_up():
    """Duff's device: a label nested in a loop is reachable by the back edge,
    which the order of the labels does not show. No condition is sound."""
    pcs = _switch_conditions()
    assert pcs[("duff", 0)] is None
    assert pcs[("duff", 1)] is None
