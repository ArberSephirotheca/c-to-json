"""Tests for what a call site says about the method it calls.

A call to the compiler's operator= and one to a user-provided operator= with
the same parameters reach a consumer as the same referencedDecl: same kind,
name and canonicalType. Only the first is a member-wise copy; the second has a
body to run. The reference now carries the method's own ``isImplicit`` and
``explicitlyDefaulted``, with the meaning and convention of the method's node.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURE = Path(__file__).parent / "fixtures" / "assign.cpp"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"


def walk(node):
    if isinstance(node, dict):
        yield node
        for v in node.values():
            yield from walk(v)
    elif isinstance(node, list):
        for v in node:
            yield from walk(v)


@pytest.fixture(scope="module")
def doc() -> dict:
    cp = subprocess.run(
        [str(C_TO_JSON), str(FIXTURE), "--", "-x", "c++",
         "--target=x86_64-unknown-linux-gnu"],
        capture_output=True, text=True, check=True,
    )
    return json.loads(cp.stdout)


def function(doc: dict, name: str) -> dict:
    return next(n for n in walk(doc)
                if n.get("kind") == "FunctionDecl" and n.get("name") == name)


def refs(node: dict, call_kind: str, name: str) -> list:
    """The referencedDecl of each ``call_kind`` in ``node`` naming ``name``,
    one per call, as the class it belongs to sees it."""
    out = []
    for call in walk(node):
        if call.get("kind") != call_kind:
            continue
        callee = call["inner"][0]
        for n in walk(callee):
            r = n.get("referencedDecl")
            if r and r.get("name") == name:
                out.append(r)
                break
    return out


def by_record(rs: list) -> dict:
    return {r["qualifier"][-1]: r for r in rs}


def flags(r: dict) -> tuple:
    return (r.get("isImplicit", False), r.get("explicitlyDefaulted"))


EXPECTED = {
    "Implicit": (True, "default"),
    "Defaulted": (False, "default"),
    "User": (False, None),
}


@pytest.mark.parametrize("call_kind",
                         ["CXXOperatorCallExpr", "CXXMemberCallExpr"])
def test_an_assignment_says_whose_operator_it_calls(doc, call_kind):
    rs = refs(function(doc, "f"), call_kind, "operator=")
    assert len(rs) == 3
    assert {k: flags(r) for k, r in by_record(rs).items()} == EXPECTED


def test_the_reference_matches_the_declaration(doc):
    decls = {}
    for rec in walk(doc):
        if rec.get("kind") != "CXXRecordDecl" or "inner" not in rec:
            continue
        for m in rec["inner"]:
            if m.get("kind") == "CXXMethodDecl" and m.get("name") == "operator=":
                decls[rec["name"]] = flags(m)
    assert decls == EXPECTED


def test_a_user_method_and_conversion_carry_neither(doc):
    f = function(doc, "f")
    get = refs(f, "CXXMemberCallExpr", "get")
    assert [flags(r) for r in get] == [(False, None)]
    conv = [n["conversionFunc"] for n in walk(f) if "conversionFunc" in n]
    assert conv and all(flags(c) == (False, None) for c in conv)
