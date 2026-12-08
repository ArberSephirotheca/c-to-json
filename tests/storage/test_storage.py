"""Tests for storage class on declarations.

The dump said nothing about storage. Two declarations that differ only in
`static` came out identical, and for a member function that is the difference
between a function that has an object and one that does not: a static method
and an instance method whose body never mentions `this` agreed on every field
including `canonicalType`, because the implicit object parameter is not part
of a member function's printed type. The only way to tell them apart was to
search the body for a `CXXThisExpr` and read its absence as an answer -- a
whole-subtree search standing in for a property the front end has at the
declaration, and wrong in exactly that corner.

Two fields, because one of them cannot answer on its own.

``storageClass`` is what this declaration spelled, as upstream clang emits it.
It settles a static local against an automatic one, and a static free function
against a non-static one.

``isStatic`` is on a method and says whether it has an object. It is separate
because ``static`` is written on the in-class declaration and not repeated on
an out-of-line definition -- so the definition, which carries the body and is
the node a consumer resolving a call lands on, spells no storage class at all.
``operator new`` is static with nothing written anywhere.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURE = Path(__file__).parent / "fixtures" / "storage.cpp"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"


@pytest.fixture(scope="module")
def doc():
    cp = subprocess.run(
        [str(C_TO_JSON), str(FIXTURE), "--", "-std=c++17"],
        capture_output=True, text=True,
    )
    assert cp.returncode == 0, cp.stderr
    return json.loads(cp.stdout)


def walk(node):
    if isinstance(node, dict):
        yield node
        for value in node.values():
            yield from walk(value)
    elif isinstance(node, list):
        for value in node:
            yield from walk(value)


def decls(doc, kind, name):
    """Full nodes only. A `referencedDecl` is a summary of one -- kind, name
    and type -- and carries none of the fields under test."""
    return [n for n in walk(doc)
            if n.get("kind") == kind and n.get("name") == name and "loc" in n]


def sole(nodes, what):
    assert len(nodes) == 1, f"expected one {what}, got {len(nodes)}"
    return nodes[0]


def test_a_static_method_is_not_an_instance_one(doc):
    """The case with a consumer waiting on it.

    These two agree on everything else, `type` and `canonicalType` included,
    so this field is carrying the whole distinction.
    """
    stat = sole(decls(doc, "CXXMethodDecl", "stat"), "stat")
    unused = sole(decls(doc, "CXXMethodDecl", "unused_this"), "unused_this")

    assert stat["isStatic"] is True
    assert "isStatic" not in unused

    assert stat["type"] == unused["type"], "fixture no longer pins the case"
    assert stat["canonicalType"] == unused["canonicalType"]
    ignore = {"isStatic", "storageClass", "id", "name", "loc", "range", "inner"}
    assert {k: v for k, v in stat.items() if k not in ignore} == \
           {k: v for k, v in unused.items() if k not in ignore}


def test_an_instance_method_says_nothing(doc):
    inst = sole(decls(doc, "CXXMethodDecl", "inst"), "inst")
    assert "isStatic" not in inst
    assert "storageClass" not in inst


def test_an_out_of_line_definition_is_still_static(doc):
    """Where ``storageClass`` alone would have answered wrongly.

    The declaration writes `static`; the definition does not, and the
    definition is the one carrying the body.
    """
    both = decls(doc, "CXXMethodDecl", "outofline")
    assert len(both) == 2, "declaration and out-of-line definition"
    definition = [n for n in both if "inner" in n]
    assert definition, "neither node has a body"
    for node in both:
        assert node["isStatic"] is True
    assert any("storageClass" not in n for n in both), \
        "the definition is expected not to respell `static`"


def test_an_implicitly_static_operator_is_static(doc):
    """``operator new`` is static by language rule, with nothing written."""
    new = sole([n for n in decls(doc, "CXXMethodDecl", "operator new")
                if n.get("qualifier") == ["S"]], "S::operator new")
    assert new["isStatic"] is True
    assert "storageClass" not in new


def test_a_static_function_is_not_a_plain_one(doc):
    assert sole(decls(doc, "FunctionDecl", "sfun"), "sfun")["storageClass"] \
        == "static"
    assert "storageClass" not in sole(decls(doc, "FunctionDecl", "nfun"), "nfun")


def test_a_static_local_is_not_an_automatic_one(doc):
    assert sole(decls(doc, "VarDecl", "cache"), "cache")["storageClass"] \
        == "static"
    assert "storageClass" not in sole(decls(doc, "VarDecl", "local"), "local")


def test_extern_says_extern(doc):
    """The field is the storage class, not a static flag wearing its name."""
    assert sole(decls(doc, "VarDecl", "elsewhere"), "elsewhere")["storageClass"] \
        == "extern"


def test_every_variable_says_whether_its_storage_is_automatic(doc):
    """``hasLocalStorage`` is Clang's ``VarDecl::hasLocalStorage()``.

    Unlike ``storageClass`` it is written when false too, so its absence means
    an older dump, never automatic storage -- the reading Faial's asynchronous
    frontend depends on.
    """
    assert sole(decls(doc, "VarDecl", "local"), "local")["hasLocalStorage"] is True
    assert sole(decls(doc, "VarDecl", "cache"), "cache")["hasLocalStorage"] is False
    assert sole(decls(doc, "VarDecl", "elsewhere"), "elsewhere")["hasLocalStorage"] is False
    parameters = decls(doc, "ParmVarDecl", "x")
    assert parameters and all(n["hasLocalStorage"] is True for n in parameters)
