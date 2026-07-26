"""Tests for the ``castKind`` attribute on cast nodes.

Every ``CastExpr`` carries ``"castKind": "<name>"`` alongside its ``type``,
spelled exactly as clang's own JSON AST dumper spells it (the string comes
from ``CastExpr::getCastKindName()``), so the vocabulary matches upstream and
introduces no new names.

Consumers could previously only re-derive the conversion by comparing a cast
node's ``type`` against its operand's. That cannot separate a
reinterpretation from a value conversion — ``BitCast`` and ``IntegralCast``
can present with the same type pair — nor cleanly distinguish transparent
structural nodes (``LValueToRValue``, ``NoOp``, the decay kinds) from real
conversions. Both distinctions are asserted below.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURES = Path(__file__).parent / "fixtures"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"

# The node types the feature request names.
REQUESTED_KINDS = {
    "ImplicitCastExpr",
    "CStyleCastExpr",
    "CXXStaticCastExpr",
    "CXXFunctionalCastExpr",
    "CXXReinterpretCastExpr",
    "CXXConstCastExpr",
}


def _walk(node):
    if isinstance(node, dict):
        yield node
        for v in node.values():
            yield from _walk(v)
    elif isinstance(node, list):
        for v in node:
            yield from _walk(v)


def _cast_nodes() -> list[dict]:
    cp = subprocess.run(
        [
            str(C_TO_JSON),
            str(FIXTURES / "cast_kinds.cpp"),
            "--",
            "-x", "c++",
            "-std=c++17",
        ],
        capture_output=True,
        text=True,
        check=True,
    )
    doc = json.loads(cp.stdout)
    return [
        n
        for n in _walk(doc)
        if isinstance(n.get("kind"), str) and n["kind"].endswith("CastExpr")
    ]


def _kinds_by_node_type() -> dict[str, set[str]]:
    by: dict[str, set[str]] = {}
    for n in _cast_nodes():
        by.setdefault(n["kind"], set()).add(n["castKind"])
    return by


def test_every_cast_node_carries_a_cast_kind():
    """No ``CastExpr`` may be emitted without ``castKind``."""
    missing = [n["kind"] for n in _cast_nodes() if "castKind" not in n]
    assert missing == [], f"cast nodes emitted without castKind: {set(missing)}"


def test_all_requested_node_types_are_annotated():
    by = _kinds_by_node_type()
    assert REQUESTED_KINDS <= set(by), (
        f"node types missing from output: {REQUESTED_KINDS - set(by)}"
    )


def test_cast_kind_uses_clang_upstream_spelling():
    """Values are clang's own names, not a c-to-json-invented vocabulary."""
    implicit = _kinds_by_node_type()["ImplicitCastExpr"]
    assert {
        "LValueToRValue",
        "IntegralCast",
        "IntegralToFloating",
        "FloatingToIntegral",
        "IntegralToBoolean",
        "ArrayToPointerDecay",
        "FunctionToPointerDecay",
    } <= implicit, implicit


def test_reinterpretation_is_distinguishable_from_value_conversion():
    """``BitCast`` vs ``IntegralCast`` — the distinction type comparison loses.

    One preserves the bit pattern, the other the value. Both can present with
    the same source/target type pair, so this is only recoverable from
    ``castKind``.
    """
    by = _kinds_by_node_type()
    assert "BitCast" in by["CStyleCastExpr"]
    assert "BitCast" in by["CXXReinterpretCastExpr"]
    assert "IntegralCast" in by["ImplicitCastExpr"]


def test_transparent_casts_are_identifiable():
    """``NoOp`` marks the structural nodes a consumer should skip."""
    by = _kinds_by_node_type()
    assert "NoOp" in by["CXXConstCastExpr"]
    assert "NoOp" in by["CXXFunctionalCastExpr"]


def test_base_to_derived_conversion_is_named():
    assert "BaseToDerived" in _kinds_by_node_type()["CXXStaticCastExpr"]
