"""Tests for the ``qualifier`` attribute on record declarations.

A record's identity is its name and its enclosing scopes. The name alone
does not separate ``a::S`` from ``b::S``, nor ``Outer::Inner`` from a
top-level ``Inner``, and a consumer keying records by the unqualified name
finds the wrong one or none at all. Every *use* of a record type is already
spelled with its scopes -- the printing policy does not suppress them -- so
the declaration was the one place left in a different vocabulary.

``"qualifier": [<outermost>, ..., <innermost>]`` closes that, with the shape
and the source the field already had for functions: the *semantic*
``DeclContext``, omitted rather than emitted empty at translation-unit
scope. Semantic is the substance, not a detail. ``struct Outer::Inner
{ ... }`` written out of line sits at the top level of the dump while
belonging to ``Outer``, so a qualifier reconstructed by descending the tree
credits it with no scope, exactly as it does for a function defined out of
line.

The property the consumer relies on is that joining the array with ``::``
and appending ``name`` reproduces the string clang prints for the record's
type -- ``printQualifiedName`` is ``printNestedNameSpecifier`` followed by
``printName``. ``test_the_key_joins_back_into_the_type_spelling`` asserts it
directly, over every record in the fixture, so it cannot drift.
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

RECORD_KINDS = ("RecordDecl", "CXXRecordDecl")

CUDA_FLAGS = [
    "-x", "cuda",
    "-nocudainc",
    "-nocudalib",
    "-I", str(DIST_INCLUDE),
    "-include", str(DIST_INCLUDE / "cuda.h"),
]


def run_c_to_json(source: str, flags: list[str], ids: bool = False) -> dict:
    argv = [str(C_TO_JSON), str(FIXTURES / source)]
    if ids:
        argv.append("--print-id")
    argv += ["--", *flags]
    cp = subprocess.run(argv, capture_output=True, text=True, check=True)
    return json.loads(cp.stdout)


def walk(node):
    if isinstance(node, dict):
        yield node
        for v in node.values():
            yield from walk(v)
    elif isinstance(node, list):
        for v in node:
            yield from walk(v)


def definitions(doc) -> list[dict]:
    """Every record definition written in the fixture.

    ``isImplicit`` drops the injected class name, which clang materialises
    inside every C++ record and which carries the record's own name; the
    field list drops the records the CUDA prologue brings in.
    """
    out = []
    for n in walk(doc):
        if n.get("kind") not in RECORD_KINDS or not n.get("completeDefinition"):
            continue
        if n.get("isImplicit"):
            continue
        fields = [i.get("name") for i in n.get("inner", [])
                  if i.get("kind") == "FieldDecl"]
        if any(f and f.startswith(("a_", "b_", "Outer", "Tpl", "Hidden",
                                   "inl_", "A_B", "Top", "Local", "Nested"))
               for f in fields):
            out.append(n)
    return out


def by_field(doc, field: str) -> list[dict]:
    """The definitions carrying ``field``, keyed on the field rather than on
    the name, since the name is half of what is under test."""
    return [
        n for n in definitions(doc)
        if any(i.get("kind") == "FieldDecl" and i.get("name") == field
               for i in n.get("inner", []))
    ]


def sole(nodes: list[dict], what: str) -> dict:
    assert len(nodes) == 1, f"expected one {what}, got {len(nodes)}"
    return nodes[0]


def key(record: dict) -> str:
    """The consumer's key: the qualifier joined with the name."""
    return "::".join(record.get("qualifier", []) + [record["name"]])


def local_var_type(doc, name: str) -> str:
    """The type clang writes for a local variable, which is the spelling a
    record declared inside a function body has to match."""
    for n in walk(doc):
        if n.get("kind") == "VarDecl" and n.get("name") == name:
            ty = n.get("type")
            if isinstance(ty, dict) and ty.get("kind") == "RecordType":
                return ty["qualType"]
    raise AssertionError(f"no VarDecl {name!r} of record type")


def lexical_qualifier(doc, target_id: str) -> list[str] | None:
    """The scopes a consumer would reconstruct by descending the dump.

    This is the reconstruction the field replaces; it is here so the test
    that motivates the feature can show the two disagreeing.
    """
    def search(node, path):
        if isinstance(node, dict):
            if node.get("id") == target_id and "range" in node:
                return path
            child_path = path
            if node.get("kind") in ("NamespaceDecl",) + RECORD_KINDS:
                if node.get("name"):
                    child_path = path + [node["name"]]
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
def scopes():
    return run_c_to_json("scopes.cu", CUDA_FLAGS)


@pytest.fixture(scope="module")
def scopes_ids():
    """The same dump with ``--print-id``, so a node can be located by
    identity rather than by shape."""
    return run_c_to_json("scopes.cu", CUDA_FLAGS, ids=True)


# --------------------------------------------------------------------------
# The motivating case: two records that differ only in their namespace
# --------------------------------------------------------------------------


def test_records_in_different_namespaces_get_different_keys(scopes):
    a_s = sole(by_field(scopes, "a_S"), "record a::S")
    b_s = sole(by_field(scopes, "b_S"), "record b::S")

    assert a_s["name"] == b_s["name"] == "S", "the names collide, as before"
    assert a_s["qualifier"] == ["a"]
    assert b_s["qualifier"] == ["b"]
    assert key(a_s) != key(b_s)


def test_the_name_stays_unqualified(scopes):
    """Consumers key on the unqualified name; the field is additive."""
    assert sole(by_field(scopes, "Outer_Inner"), "Outer::Inner")["name"] == "Inner"


# --------------------------------------------------------------------------
# The semantic source, which is what makes this a field and not a walk
# --------------------------------------------------------------------------


def test_an_out_of_line_member_class_belongs_to_its_class(scopes):
    """``struct Outer::Inner { ... }`` sits at the top level of the dump."""
    inner = sole(by_field(scopes, "Outer_Inner"), "Outer::Inner")
    assert inner["qualifier"] == ["Outer"]


def test_the_lexical_nesting_disagrees_with_the_semantic_scope(scopes_ids):
    """Baseline. Reconstructing from the tree is what goes wrong.

    The out-of-line definition is a child of the translation unit, so a
    consumer descending and collecting enclosing records credits it with no
    scope -- while the type that names it is spelled ``Outer::Inner``.
    """
    inner = sole(by_field(scopes_ids, "Outer_Inner"), "Outer::Inner")
    assert lexical_qualifier(scopes_ids, inner["id"]) == [], (
        "expected the out-of-line definition to read as un-scoped"
    )
    assert inner["qualifier"] == ["Outer"], "while the field says otherwise"


# --------------------------------------------------------------------------
# The scope shapes
# --------------------------------------------------------------------------


def test_nested_namespaces_give_one_entry_each(scopes):
    assert sole(by_field(scopes, "A_B_Deep"), "A::B::Deep")["qualifier"] == ["A", "B"]


def test_translation_unit_scope_omits_the_field(scopes):
    """Absence means the same thing as ``[]``, and is the common case."""
    assert "qualifier" not in sole(by_field(scopes, "Top_t"), "Top")


def test_a_record_declared_in_a_body_has_no_qualifier(scopes):
    assert "qualifier" not in sole(by_field(scopes, "Local_l"), "Local")


# --------------------------------------------------------------------------
# The scopes a type name cannot mention, which the key must not carry either
# --------------------------------------------------------------------------


def test_an_anonymous_namespace_contributes_nothing(scopes):
    """clang writes the type as ``Hidden``, so the key is ``Hidden``.

    ``printNestedNameSpecifier`` would say ``(anonymous namespace)``, which
    is right for a *name* and wrong for a key compared against a type: it
    matches no spelling clang ever produces. The scope is unnameable and
    per-translation-unit, so nothing is lost by dropping it -- two such
    records already share one type spelling.
    """
    hidden = sole(by_field(scopes, "Hidden_h"), "Hidden")
    assert "qualifier" not in hidden
    assert key(hidden) == "Hidden"


def test_a_redundant_inline_namespace_is_dropped(scopes):
    """``inl::v1::Ver`` is written ``inl::Ver``; the key follows."""
    ver = sole(by_field(scopes, "inl_Ver"), "inl::Ver")
    assert ver["qualifier"] == ["inl"]
    assert key(ver) == "inl::Ver"


def test_a_record_in_a_local_class_stops_at_the_function(scopes):
    """The type is ``Nested::Deeper``, never ``host()::Nested::Deeper``.

    ``printNestedNameSpecifier`` tests only the immediate context, so it
    would keep the enclosing function; a type name cannot reach out of a body
    and neither can the key.
    """
    deeper = sole(by_field(scopes, "Nested_Deeper"), "Nested::Deeper")
    assert deeper["qualifier"] == ["Nested"]
    assert key(deeper) == local_var_type(scopes, "w") == "Nested::Deeper"


def test_class_template_instantiations_stay_apart(scopes):
    """``Tpl<int>::In`` and ``Tpl<float>::In`` share a name.

    Only the template arguments in the qualifier separate them, which is why
    the entry carries them.
    """
    ins = by_field(scopes, "Tpl_In")
    keys = {key(r) for r in ins}
    assert "Tpl<int>::In" in keys
    assert "Tpl<float>::In" in keys
    assert len({r["name"] for r in ins}) == 1, (
        "same name, so the qualifier is doing all the work"
    )


# --------------------------------------------------------------------------
# The property the consumer relies on
# --------------------------------------------------------------------------


def parameter_types(doc, fn: str) -> set[str]:
    """The record type each parameter of ``fn`` points at, pointer stripped.

    Restricted to one function so the set is the fixture's own spellings and
    nothing the CUDA prologue declares.
    """
    out = set()
    for n in walk(doc):
        if n.get("kind") != "FunctionDecl" or n.get("name") != fn:
            continue
        for p in n.get("inner", []):
            if p.get("kind") != "ParmVarDecl":
                continue
            ty = p.get("type")
            if isinstance(ty, dict) and ty.get("kind") == "PointerType":
                out.add(ty["pointee"]["qualType"])
    return out


def test_the_key_joins_back_into_the_type_spelling(scopes):
    """``"::".join(qualifier + [name])`` is what clang prints for the type.

    Asserted over every record the fixture declares at namespace or class
    scope, against the spelling clang independently chose for the parameter
    that uses it. This is the whole contract: a consumer compares the joined
    key whole and never splits a qualified spelling on ``::``, which would
    break on the first template argument containing one.
    """
    spellings = parameter_types(scopes, "k")
    # The two records declared inside a body have no parameter to compare
    # against; test_a_record_in_a_local_class_stops_at_the_function covers
    # them against the local variable instead. The uninstantiated template
    # pattern has no use site at all.
    in_a_body = ("Local_l", "Nested_Deeper")
    keyed = {
        key(r) for r in definitions(scopes)
        if not any(i.get("name") in in_a_body for i in r.get("inner", []))
        and key(r) != "Tpl::In"
    }
    assert keyed <= spellings, sorted(keyed - spellings)
    assert {"a::S", "b::S", "Outer::Inner", "Tpl<int>::In", "Tpl<float>::In",
            "A::B::Deep", "Top", "Hidden", "inl::Ver"} <= keyed


# --------------------------------------------------------------------------
# C, where a nested struct is not scoped
# --------------------------------------------------------------------------


def nested_inner(doc) -> list[dict]:
    return [n for n in walk(doc)
            if n.get("kind") in RECORD_KINDS and n.get("name") == "Inner"
            and not n.get("isImplicit")]


def test_c_nested_struct_stays_unqualified():
    """C has no class scope, and clang's DeclContext says so.

    ``struct Inner`` names the record from anywhere in the file, so a
    qualifier of ``["Outer"]`` here would key it as ``Outer::Inner`` and stop
    it matching its own type spelling.
    """
    inner = nested_inner(run_c_to_json("c_nested.c", ["-x", "c"]))
    assert inner, "no record Inner"
    assert all("qualifier" not in n for n in inner)


def test_the_same_text_as_cxx_scopes_the_nested_struct():
    """The counterpart, so the C case reads as a fact about C, not luck.

    One text, two languages, two answers: the field follows the language
    because it is taken from the DeclContext, not from the nesting.
    """
    inner = nested_inner(run_c_to_json("c_nested.c", ["-x", "c++"]))
    assert inner, "no record Inner"
    assert all(n["qualifier"] == ["Outer"] for n in inner)
