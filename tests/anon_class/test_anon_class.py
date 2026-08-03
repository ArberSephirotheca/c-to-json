"""Tests for spelling an anonymous class the way its type is spelled.

A lambda's ``operator()`` was qualified by ``(anonymous class)``, which names
no particular class. Two lambdas written in one function produce two closures
that share that string, share their enclosing scopes, and at one signature
share their canonical type -- so their two ``operator()`` declarations were
indistinguishable, in a dump that already told their *values* apart::

    (lambda at .../two_lambdas.cu:9:17)
    (lambda at .../two_lambdas.cu:10:17)

The information existed; only the declaration side discarded it. A record
whose tag is anonymous is now spelled in a qualifier the way clang spells it
as a type, through the same ``TagDecl::printName`` the type printer calls, so
two of them in one scope are two names.

The closure's own ``CXXRecordDecl`` carried no name either, leaving a consumer
holding that node with nothing to call the class it was looking at. It carries
that same spelling now, so a value of the class, the class, and the methods of
the class all say one thing.

Named classes are untouched -- their qualifier was already precise, and
carries template arguments where they apply.
"""
from __future__ import annotations

import json
import re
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

LAMBDA = re.compile(r"^\(lambda at .*two_lambdas\.cu:(\d+):(\d+)\)$")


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
        [str(C_TO_JSON), str(FIXTURES / "two_lambdas.cu"), "--", *CUDA_FLAGS],
        capture_output=True,
        text=True,
        check=True,
    )
    return json.loads(cp.stdout)


def sole(found: list, what: str):
    assert len(found) == 1, f"expected one {what}, got {len(found)}"
    return found[0]


def in_fixture(n: dict) -> bool:
    """Written in the fixture rather than in the CUDA prologue, which brings
    in a dozen records with an ``operator()`` of their own."""
    return n.get("loc", {}).get("file", "").endswith("two_lambdas.cu")


def closures(doc) -> list[dict]:
    """The two closure records, in the order they were written.

    Found by the operator() they contain rather than by name, since the name
    is what is under test.
    """
    out = [n for n in walk(doc)
           if n.get("kind") == "CXXRecordDecl" and n.get("completeDefinition")
           and in_fixture(n)
           and any(i.get("kind") == "CXXMethodDecl"
                   and i.get("name") == "operator()"
                   for i in n.get("inner", []))]
    assert len(out) == 2, f"expected two closures, got {len(out)}"
    return out


def call_operators(doc) -> list[dict]:
    return [i for c in closures(doc) for i in c["inner"]
            if i.get("kind") == "CXXMethodDecl" and i.get("name") == "operator()"]


def value_types(doc) -> dict:
    """The type of each lambda variable, which is the spelling to match."""
    out = {}
    for n in walk(doc):
        if n.get("kind") == "VarDecl" and n.get("name") in ("first", "second") \
                and "range" in n:
            ty = n["type"]
            out[n["name"]] = ty if isinstance(ty, str) else ty["qualType"]
    assert set(out) == {"first", "second"}
    return out


def method(doc, name: str, qualifier: list[str]) -> dict:
    return sole([n for n in walk(doc)
                 if n.get("kind") == "CXXMethodDecl" and n.get("name") == name
                 and n.get("qualifier") == qualifier and "range" in n],
                f"method {'::'.join(qualifier + [name])}")


def stripped(n: dict) -> dict:
    """A node without its position, its children, or the field under test."""
    return {k: v for k, v in n.items()
            if k not in ("loc", "range", "inner", "qualifier",
                         "qualifierParts")}


# --------------------------------------------------------------------------
# The motivating case
# --------------------------------------------------------------------------


def test_two_lambdas_in_one_scope_are_two_names(doc):
    ops = call_operators(doc)
    quals = [o["qualifier"] for o in ops]
    assert quals[0] != quals[1], "the two closures are two scopes"
    for q in quals:
        assert q[0] == "host", "the enclosing function is still there"
        assert LAMBDA.match(q[1]), q[1]
    assert {LAMBDA.match(q[1]).group(1) for q in quals} == {"9", "10"}, (
        "each names the line it was written at"
    )


def test_nothing_else_separates_the_two_methods(doc):
    """Baseline. The qualifier is carrying the whole distinction.

    Strip it and the two ``operator()`` nodes are equal -- same name, same
    type, same canonical type. Redoing the match on anything else in the
    node reaches both or neither.
    """
    a, b = call_operators(doc)
    assert stripped(a) == stripped(b)
    assert a["canonicalType"] == b["canonicalType"] == "void (int) const"


def test_the_component_is_the_spelling_the_type_uses(doc):
    """What the request asks for: one vocabulary on both sides.

    The qualifier's last component is exactly what clang prints for the type
    of a value of that closure, so a consumer holding either can find the
    other.
    """
    spellings = set(value_types(doc).values())
    assert len(spellings) == 2
    assert {o["qualifier"][1] for o in call_operators(doc)} == spellings


def test_the_structured_form_says_the_same(doc):
    """``qualifierParts`` stays parallel: a component with no arguments."""
    for o in call_operators(doc):
        assert o["qualifierParts"] == [{"name": "host"},
                                       {"name": o["qualifier"][1]}]


# --------------------------------------------------------------------------
# The closure's own node
# --------------------------------------------------------------------------


def test_the_closure_record_names_itself(doc):
    """It carried neither name nor qualifier: nothing to call it by."""
    assert {c["name"] for c in closures(doc)} == set(value_types(doc).values())


def test_a_value_the_class_and_its_methods_all_say_one_thing(doc):
    """The three ends of the same knot, asserted together.

    The type of the variable, the name on the record that declares the
    closure's members, and the scope on the method -- one string, per
    closure.
    """
    by_value = value_types(doc)
    for c in closures(doc):
        op = sole([i for i in c["inner"]
                   if i.get("kind") == "CXXMethodDecl"
                   and i.get("name") == "operator()"], "operator()")
        assert c["name"] == op["qualifier"][1]
        assert c["name"] in by_value.values()
    assert len({c["name"] for c in closures(doc)}) == 2


def test_the_record_has_no_qualifier_of_its_own(doc):
    """A record's qualifier is its *enclosing* scopes, spelled as a type
    name spells them -- and a type name cannot reach out of a function body,
    so a closure written in one has none. Its name is what identifies it,
    and joining the two still reproduces the type spelling."""
    for c in closures(doc):
        assert "qualifier" not in c
        assert "::".join([c["name"]]) in value_types(doc).values()


# --------------------------------------------------------------------------
# What is left alone
# --------------------------------------------------------------------------


def test_a_named_class_is_unchanged(doc):
    assert method(doc, "m", ["Named"])["qualifier"] == ["Named"]


def test_a_named_class_template_still_carries_its_arguments(doc):
    m = method(doc, "m", ["Tpl<int>"])
    assert m["qualifierParts"] == [
        {"name": "Tpl",
         "templateArgs": [{"kind": "TemplateArgument", "argKind": "type",
                           "type": "int"}]},
    ]
