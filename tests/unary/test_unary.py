"""Tests for the ``isPostfix`` attribute on ``UnaryOperator`` nodes.

``i++`` and ``++i`` share the opcode ``++``; only the postfix form yields the
old value. A postfix operator carries ``"isPostfix": true``; a prefix one,
and every other unary operator, carries no such key, so their output is the
same as before.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURES = Path(__file__).parent / "fixtures"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"


def _walk(node):
    if isinstance(node, dict):
        yield node
        for v in node.values():
            yield from _walk(v)
    elif isinstance(node, list):
        for v in node:
            yield from _walk(v)


def _unary_nodes() -> list[dict]:
    cp = subprocess.run(
        [str(C_TO_JSON), str(FIXTURES / "increments.c")],
        capture_output=True,
        text=True,
        check=True,
    )
    return [n for n in _walk(json.loads(cp.stdout)) if n.get("kind") == "UnaryOperator"]


def test_postfix_operators_are_marked():
    ops = [(n["opcode"], n.get("isPostfix")) for n in _unary_nodes()]
    assert ops == [("++", True), ("++", None), ("--", True), ("--", None), ("-", None)]


def test_prefix_operators_carry_no_key():
    assert all(n.get("isPostfix") in (None, True) for n in _unary_nodes())
    assert not any("isPostfix" in n for n in _unary_nodes() if n["opcode"] == "-")
