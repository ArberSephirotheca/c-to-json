"""Tests for the ``qualifier`` attribute on function declarations.

A ``FunctionDecl`` whose enclosing named scopes are non-empty carries
``"qualifier": [<outermost>, ..., <innermost>]``, and so does every bare
declaration reference to a function -- a ``DeclRefExpr``'s
``referencedDecl``, a launch record's ``kernel``. A function at
translation-unit scope omits the field; absence means the same as ``[]``.

The field exists because the dump's nesting answers a different question.
A consumer reconstructing a function's namespaces by descending the tree
and collecting ``NamespaceDecl`` names reads the *lexical* nesting, and
C++ lets lexical and semantic scope differ. ``__global__ void N::k(int *)``
written out of line sits at the top level of the dump while belonging to
``N``, so the reconstruction credits it with no namespace, it stops
matching the declaration it defines, and the call from the launch site is
left with no visible body -- in a file the user named on the command line.

``qualifier`` is computed from the semantic ``DeclContext``, so both
spellings of a definition agree. That is the property nearly every test
below asserts, in one scope shape or another.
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


def run_c_to_json(*sources: str, flags: list[str] | None = None) -> dict:
    args = [str(C_TO_JSON), *(flags or [])]
    args += [str(FIXTURES / s) for s in sources]
    args += ["--", *CUDA_FLAGS]
    cp = subprocess.run(args, capture_output=True, text=True, check=True)
    return json.loads(cp.stdout)


def walk(node):
    if isinstance(node, dict):
        yield node
        for v in node.values():
            yield from walk(v)
    elif isinstance(node, list):
        for v in node:
            yield from walk(v)


def declarations(doc, name: str) -> list[dict]:
    """Every FunctionDecl of ``name``, wherever it sits in the tree.

    Deliberately not restricted to ``inner[]`` of the root: half the point
    is that a declaration and its definition need not sit at the same
    depth.
    """
    return [
        n for n in walk(doc)
        if n.get("kind") in ("FunctionDecl", "CXXMethodDecl")
        and n.get("name") == name
        and "range" in n  # a node proper, not a bare decl ref
    ]


def has_body(fn: dict) -> bool:
    return any(c.get("kind") == "CompoundStmt" for c in fn.get("inner", []))


def lexical_qualifier(doc, target_id: str) -> list[str] | None:
    """The namespaces a consumer would reconstruct by descending the dump.

    This is the reconstruction the field replaces; it is here so the test
    that motivates the feature can show the two disagreeing.
    """
    def search(node, path):
        if isinstance(node, dict):
            if node.get("id") == target_id and "range" in node:
                return path
            child_path = path
            if node.get("kind") == "NamespaceDecl":
                child_path = path + [node.get("name")]
            for v in node.values():
                found = search(v, child_path)
                if found is not None:
                    return found
        elif isinstance(node, list):
            for v in node:
                found = search(v, path)
                if found is not None:
                    return found
        return None

    return search(doc, [])


@pytest.fixture(scope="module")
def ns_dump():
    """The launch site and both spellings of the definition, in one run."""
    return run_c_to_json(
        "ns_main.cu", "ns_out_of_line.cu", "ns_in_braces.cu",
        flags=["-print-id", "-launch-params"],
    )


@pytest.fixture(scope="module")
def scopes_dump():
    return run_c_to_json("scopes.cu")


# --------------------------------------------------------------------------
# The motivating case: an out-of-line definition
# --------------------------------------------------------------------------


def test_the_lexical_nesting_disagrees_with_the_semantic_scope(ns_dump):
    """Baseline. Reconstructing from the tree is what goes wrong.

    The out-of-line definition sits at the top level of the dump, so a
    consumer descending and collecting NamespaceDecls credits it with no
    namespace, while every other declaration of the same function gets N.
    """
    reconstructed = {
        tuple(lexical_qualifier(ns_dump, d["id"]) or [])
        for d in declarations(ns_dump, "k")
    }
    assert reconstructed == {("N",), ()}, (
        "expected the out-of-line definition to read as un-namespaced"
    )


def test_every_declaration_of_the_kernel_agrees_on_its_qualifier(ns_dump):
    decls = declarations(ns_dump, "k")
    assert len(decls) == 5, "three copies of the declaration, two definitions"
    assert all(d["qualifier"] == ["N"] for d in decls)


def test_both_spellings_of_the_definition_agree(ns_dump):
    bodies = [d for d in declarations(ns_dump, "k") if has_body(d)]
    assert len(bodies) == 2, "one out of line, one inside the braces"
    assert bodies[0]["qualifier"] == bodies[1]["qualifier"] == ["N"]


def test_the_launch_site_can_reach_a_body(ns_dump):
    """(name, qualifier, canonicalType) resolves the call to a definition."""
    launches = [n for n in ns_dump["inner"] if n.get("kind") == "LaunchParam"]
    assert len(launches) == 1
    kernel = launches[0]["kernel"]
    assert (kernel["name"], kernel["qualifier"]) == ("k", ["N"])

    matched = [
        d for d in declarations(ns_dump, "k")
        if d["name"] == kernel["name"]
        and d["qualifier"] == kernel["qualifier"]
        and d["canonicalType"] == kernel["canonicalType"]
        and has_body(d)
    ]
    assert len(matched) == 2, "both definitions are of the function launched"


def test_the_field_reaches_bare_declaration_references(ns_dump):
    refs = [
        n["referencedDecl"] for n in walk(ns_dump)
        if n.get("kind") == "DeclRefExpr"
        and n.get("referencedDecl", {}).get("name") == "k"
    ]
    assert refs, "no reference to the kernel found"
    assert all(r["qualifier"] == ["N"] for r in refs)


def test_the_name_stays_unqualified(ns_dump):
    """Consumers key on the unqualified name; the field is additive."""
    assert {d["name"] for d in declarations(ns_dump, "k")} == {"k"}


# --------------------------------------------------------------------------
# The scope shapes, each written both ways where C++ allows two spellings
# --------------------------------------------------------------------------


@pytest.mark.parametrize(
    "name, expected",
    [
        # Nested namespaces give one entry each.
        ("deep", ["A", "B"]),
        # Class scope appears as an entry, so two member functions that
        # share a name and a canonical type stay apart.
        ("m", ["N", "C"]),
        # An anonymous namespace has no name to contribute; whatever stands
        # in for it, the two blocks must agree.
        ("anon", ["(anonymous namespace)"]),
    ],
)
def test_both_spellings_share_one_qualifier(scopes_dump, name, expected):
    decls = declarations(scopes_dump, name)
    assert len(decls) == 2, "one declaration and one definition"
    assert [has_body(d) for d in decls] == [False, True]
    assert all(d["qualifier"] == expected for d in decls)


@pytest.mark.parametrize("name", ["plainc", "toplevel", "use", "host"])
def test_translation_unit_scope_omits_the_field(scopes_dump, name):
    """Including ``extern "C"``: it changes linkage, not the name.

    A LinkageSpecDecl is not a NamedDecl, so it contributes nothing and
    ``plainc`` is indistinguishable from a plain top-level function.
    """
    decls = declarations(scopes_dump, name)
    assert decls, f"{name} not found"
    assert all("qualifier" not in d for d in decls)


def test_a_function_declared_in_a_body_has_no_qualifier(scopes_dump):
    decls = declarations(scopes_dump, "localdecl")
    assert decls
    assert all("qualifier" not in d for d in decls)


def test_class_template_instantiations_stay_apart(scopes_dump):
    """``Tpl<int>::f`` and ``Tpl<float>::f`` share a name and a type.

    Only the template arguments in the qualifier separate them, which is
    why the entry carries them.
    """
    fs = declarations(scopes_dump, "f")
    quals = {tuple(d["qualifier"]) for d in fs}
    assert ("Tpl<int>",) in quals
    assert ("Tpl<float>",) in quals
    assert len({d["canonicalType"] for d in fs}) == 1, (
        "same canonical type, so the qualifier is doing all the work"
    )
