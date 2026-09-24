"""Tests for the ``canonicalType`` attribute on function declarations.

Every ``FunctionDecl`` carries ``"canonicalType": "<type>"`` beside its
``type``, and so does every bare declaration reference to a function --
a ``DeclRefExpr``'s ``referencedDecl``, a launch record's ``kernel``.

The field exists because a consumer reading several sources in one
invocation identifies a function by (name, printed type). Ids cannot serve:
they are per-tree allocations, so a declaration reached through a shared
header gets a fresh id in each input's tree, and a call in one file can
never point at a definition in another. The printed type as written is too
fine-grained for the job -- ``void (int *)`` and ``void (int *__restrict)``
are one function, joined by clang into a single redeclaration chain without
a diagnostic, yet they print differently, and a consumer that matched on
them would find no body for the function its call site names.

``canonicalType`` is what clang's own type comparison uses. It resolves
typedefs and drops the top-level parameter qualifiers that function-type
formation deletes, while keeping qualifiers whose position makes them
significant -- which is why stripping them from the printed string
downstream is not a sound substitute, and is asserted below.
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


def functions(doc, name: str) -> list[dict]:
    return [
        n for n in doc["inner"]
        if n.get("kind") == "FunctionDecl" and n.get("name") == name
    ]


def has_body(fn: dict) -> bool:
    return any(c.get("kind") == "CompoundStmt" for c in fn.get("inner", []))


@pytest.fixture(scope="module")
def restrict_dump():
    """The launching file and the defining file, in one invocation."""
    return run_c_to_json(
        "restrict_main.cu", "restrict_def.cu",
        flags=["-print-id", "-launch-params"],
    )


@pytest.fixture(scope="module")
def sugar_dump():
    return run_c_to_json("sugar_def.cu")


# --------------------------------------------------------------------------
# The load-bearing case: a call site and a definition in different files
# --------------------------------------------------------------------------


def test_the_written_types_disagree(restrict_dump):
    """Baseline. Without the new field the pair cannot be matched.

    The prototype prints its parameter bare and the definition prints it
    qualified, so a consumer keying on ``type`` sees two functions and finds
    no body for the one the launch site names.
    """
    written = {f["type"]["qualType"] for f in functions(restrict_dump, "k")}
    assert written == {"void (int *)", "void (int *__restrict)"}


def test_the_declarations_really_are_separately_allocated(restrict_dump):
    """Sanity check: matching on ``id`` is not open to us.

    The same prototype in the same header appears in both trees under
    different ids, which is what forces identity through the printed type.
    """
    ids = [f["id"] for f in functions(restrict_dump, "k")]
    assert len(ids) == 3, "two copies of the prototype and one definition"
    assert len(set(ids)) == 3


def test_every_declaration_of_the_kernel_shares_one_canonical_type(
    restrict_dump,
):
    canonical = {f["canonicalType"] for f in functions(restrict_dump, "k")}
    assert canonical == {"void (int *)"}


def test_the_definition_is_reachable_from_the_launch_sites_canonical_type(
    restrict_dump,
):
    """The whole point: (name, canonicalType) resolves the call to a body."""
    launches = [
        n for n in restrict_dump["inner"] if n.get("kind") == "LaunchParam"
    ]
    assert len(launches) == 1
    kernel = launches[0]["kernel"]
    assert kernel["name"] == "k"

    matched = [
        f for f in functions(restrict_dump, "k")
        if f["name"] == kernel["name"]
        and f["canonicalType"] == kernel["canonicalType"]
        and has_body(f)
    ]
    assert len(matched) == 1
    assert matched[0]["id"] != kernel["id"], (
        "the launch names a prototype; the body is another declaration"
    )


def test_the_field_reaches_bare_declaration_references(restrict_dump):
    """A ``DeclRefExpr``'s referencedDecl carries it too, not just decls."""
    refs = [
        n["referencedDecl"] for n in walk(restrict_dump)
        if n.get("kind") == "DeclRefExpr"
        and n.get("referencedDecl", {}).get("name") == "k"
    ]
    assert refs, "no reference to the kernel found"
    for ref in refs:
        assert ref["canonicalType"] == "void (int *)"


def test_the_written_type_is_left_alone(restrict_dump):
    """``type`` still says what was written; the new field is additive.

    The as-written parameter types carry information beyond identity -- what
    may be written through, what a diagnostic should print -- so
    canonicalising them in place would move unrelated behaviour.
    """
    definition = [f for f in functions(restrict_dump, "k") if has_body(f)]
    assert len(definition) == 1
    assert definition[0]["type"]["qualType"] == "void (int *__restrict)"


# --------------------------------------------------------------------------
# The same shape without __restrict__
# --------------------------------------------------------------------------


@pytest.mark.parametrize(
    "name, written, canonical",
    [
        # A top-level const on a by-value parameter is deleted when the
        # function type is formed.
        ("byval", ["void (int)", "void (const int)"], "void (int)"),
        # A typedef names the type it aliases.
        ("tdef", ["void (unsigned long)", "void (size_t)"],
         "void (unsigned long)"),
        # An elaborated type specifier names the same record.
        ("sref", ["void (struct S *)", "void (S *)"], "void (S *)"),
    ],
)
def test_sugar_differences_collapse(sugar_dump, name, written, canonical):
    decls = functions(sugar_dump, name)
    assert [f["type"]["qualType"] for f in decls] == written, (
        "prototype, then definition")
    assert {f["canonicalType"] for f in decls} == {canonical}


# --------------------------------------------------------------------------
# What the canonical type must not collapse
# --------------------------------------------------------------------------


def test_a_qualifier_below_the_top_level_survives(sugar_dump):
    """``void (int *__restrict *)`` is genuinely not ``void (int **)``.

    Position decides the meaning, which is what a string edit downstream
    cannot see -- the reason this has to be computed here.
    """
    nested = {f["canonicalType"] for f in functions(sugar_dump, "nested")}
    plain = {f["canonicalType"] for f in functions(sugar_dump, "plain")}
    assert nested == {"void (int *__restrict *)"}
    assert plain == {"void (int **)"}
    assert not (nested & plain)
