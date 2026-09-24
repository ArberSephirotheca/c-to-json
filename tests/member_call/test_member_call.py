"""Tests for ``referencedDecl`` on a member call.

A call written on an object gave no way to tell which declaration it
resolved to, while the same call written as an operator did. ``r[1]``
arrives as a ``DeclRefExpr`` carrying the method; ``r.get(0)`` arrived as a
``MemberExpr`` carrying the *receiver*, with the method's name beside it and
nothing else.

The name and the receiver's type are not enough to get back to the
declaration. ``Acc::get(long)`` and ``Acc::get(long) const`` share a name and
an arity and differ only in a trailing const that is not written at the call
site and not derivable from the receiver -- whose type is ``Acc`` either way.
A consumer would have to redo overload resolution to choose between them, and
the facts it would need are not in the node. The distinction is in the dump,
on the declarations, as ``float (long)`` against ``float (long) const``; it
was only the call that could not reach it. A class offering a const and a
non-const accessor produces one such overload set per accessor.

A ``MemberExpr`` that names a bound member function now carries
``referencedDecl`` in the shape a ``DeclRefExpr`` already uses. The receiver
stays where it is, in ``inner[0]``, and ``name`` and ``type`` stay as they
were: this is an addition. A field access carries nothing new, since a name
and a receiver type do settle a field.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURES = Path(__file__).parent / "fixtures"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"
DIST_INCLUDE = REPO_ROOT / "dist-include"

CUDA_FLAGS = [
    "-x", "cuda",
    "-nocudainc",
    "-nocudalib",
    "-I", str(DIST_INCLUDE),
    "-include", str(DIST_INCLUDE / "cuda.h"),
]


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
        [str(C_TO_JSON), str(FIXTURES / "member_call.cu"), "--", *CUDA_FLAGS],
        capture_output=True,
        text=True,
        check=True,
    )
    return json.loads(cp.stdout)


def member_exprs(doc, name: str) -> list[dict]:
    return [n for n in walk(doc)
            if n.get("kind") == "MemberExpr" and n.get("name") == name]


def sole(found: list, what: str):
    assert len(found) == 1, f"expected one {what}, got {len(found)}"
    return found[0]


def methods(doc, name: str) -> list[dict]:
    """The declarations of ``name``, as nodes rather than as references."""
    return [n for n in walk(doc)
            if n.get("kind") == "CXXMethodDecl" and n.get("name") == name
            and "range" in n]


def has_body(fn: dict) -> bool:
    return any(c.get("kind") == "CompoundStmt" for c in fn.get("inner", []))


def stripped(n: dict) -> dict:
    """A node without its position, its children, or the new field."""
    return {k: v for k, v in n.items()
            if k not in ("loc", "range", "inner", "referencedDecl")}


# --------------------------------------------------------------------------
# The motivating case
# --------------------------------------------------------------------------


def test_a_member_call_names_the_method(doc):
    calls = member_exprs(doc, "get")
    assert len(calls) == 2, "one call on a non-const receiver, one on a const"
    for c in calls:
        assert c["referencedDecl"]["kind"] == "CXXMethodDecl"
        assert c["referencedDecl"]["name"] == "get"


def test_the_two_overloads_are_told_apart(doc):
    """The const one and the non-const one, from two call sites."""
    got = {c["referencedDecl"]["canonicalType"]
           for c in member_exprs(doc, "get")}
    assert got == {"float (long)", "float (long) const"}


def test_nothing_else_in_the_node_separates_them(doc):
    """Baseline. The field is not restating what was already there.

    Both call sites are a MemberExpr of the same kind, the same name and the
    same type -- ``<bound member function type>`` either way. Strip the new
    field and the two nodes are equal.
    """
    a, b = member_exprs(doc, "get")
    assert stripped(a) == stripped(b)
    assert a["type"] == b["type"] == "<bound member function type>"
    assert a["referencedDecl"] != b["referencedDecl"], "while the field differs"


def test_the_reference_reaches_the_declaration(doc):
    """(name, qualifier, canonicalType) resolves each call to one body.

    This is the same key a consumer already uses for a function, so the two
    ends of the match are in one vocabulary.
    """
    for c in member_exprs(doc, "get"):
        ref = c["referencedDecl"]
        matched = [
            m for m in methods(doc, "get")
            if m["name"] == ref["name"]
            and m["qualifier"] == ref["qualifier"]
            and m["canonicalType"] == ref["canonicalType"]
        ]
        assert len(matched) == 1, ref["canonicalType"]
        assert has_body(matched[0])


# --------------------------------------------------------------------------
# The shape, which is the one an operator call already had
# --------------------------------------------------------------------------


def test_the_shape_matches_an_operator_call(doc):
    """``r.get(0)`` and ``r[1]`` stop being two different problems."""
    op = sole([n for n in walk(doc)
               if n.get("kind") == "DeclRefExpr"
               and n.get("referencedDecl", {}).get("name") == "operator[]"],
              "call of operator[]")
    call = member_exprs(doc, "only")[0]
    assert set(call["referencedDecl"]) == set(op["referencedDecl"])
    assert call["referencedDecl"]["qualifier"] == ["Acc"]
    assert call["referencedDecl"]["qualifierParts"] == [{"name": "Acc"}]


# --------------------------------------------------------------------------
# What is left alone
# --------------------------------------------------------------------------


def test_a_field_access_carries_no_reference(doc):
    """A name and a receiver type do settle a field, so nothing is added.

    Over every access in the fixture: the one written on the parameter, and
    the implicit ``this->data_`` in each method body.
    """
    accesses = member_exprs(doc, "data_")
    assert len(accesses) == 5, "one per method body, plus the one in k"
    assert all("referencedDecl" not in a for a in accesses)
    on_parm = sole([a for a in accesses
                    if a["inner"][0]["kind"] == "DeclRefExpr"], "r.data_")
    assert on_parm["type"]["kind"] == "PointerType"
    assert on_parm["type"]["pointee"] == "float"


def test_the_receiver_stays_where_it_is(doc):
    """The object is still the first child, and name and type still there."""
    for c in member_exprs(doc, "get"):
        assert c["name"] == "get"
        receiver = c["inner"][0]
        assert receiver["kind"] == "DeclRefExpr"
        assert receiver["referencedDecl"]["kind"] == "ParmVarDecl"
        assert receiver["referencedDecl"]["name"] in ("r", "a")
