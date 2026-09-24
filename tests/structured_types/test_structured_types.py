"""Tests for structured types: a type as a structure, not a spelling.

A compound type used to reach a consumer as text -- ``Key<2U> *``,
``const Plain &``, ``unsigned int[2]``. Anything it wants to know about what
the type is built from it has to recover by parsing C++ type syntax, and the
parse does not even settle the common question: the two spellings clang uses
for one specialisation (``Key<2U>`` as written, ``Key<2>`` canonical) match
neither each other nor the ``templateArgs`` on the declaration, which say the
integral value 2. A member access through a pointer could not be tied to the
record that declares the member.

Now every type says what it is: its clang Type class as ``kind``,
its qualifiers as a list, and the types it is built from under ``pointee``,
``elementType`` and ``desugared``. The declaration a record type names is
carried in the fields the declaration's own node uses, so the two are joined
as they stand.

Two rules the tests below pin, because a consumer reads the output by them:

* A bare string is an unqualified builtin's name and nothing else -- a name to
  look up, never a spelling to take apart. ``const unsigned int`` is an object
  with ``qualifiers``, not the string.
* Sugar that resolves is folded away, so a pointer to a specialisation arrives
  as a pointer to that record, with the written spelling kept in ``qualType``.
  A typedef is kept, because consumers key on typedef names; anything
  dependent is kept, having nothing to fold to.

This is the only form. ``--structured-types``, which once turned it on, is
still accepted so callers that pass it keep working, and changes nothing.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURE = Path(__file__).parent / "fixtures" / "types.cpp"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"

TARGET = "--target=x86_64-unknown-linux-gnu"


def walk(node):
    if isinstance(node, dict):
        yield node
        for v in node.values():
            yield from walk(v)
    elif isinstance(node, list):
        for v in node:
            yield from walk(v)


def dump(*flags: str) -> dict:
    cp = subprocess.run(
        [str(C_TO_JSON), str(FIXTURE), *flags, "--", "-x", "c++", TARGET],
        capture_output=True, text=True, check=True,
    )
    return json.loads(cp.stdout)


@pytest.fixture(scope="module")
def structured() -> dict:
    return dump()


@pytest.fixture(scope="module")
def structured_with_ids() -> dict:
    return dump("--print-id")


def decl_types(doc: dict, name: str) -> list:
    """Every type reported for a declaration called ``name``.

    A template's pattern and its instantiation declare the same names, and a
    declaration is reported again at each reference to it, so several of
    these come back; identical ones are collapsed and the caller says which
    of the rest it means.
    """
    found = [n["type"] for n in walk(doc)
             if n.get("name") == name and "type" in n
             and n.get("kind") in ("VarDecl", "ParmVarDecl", "FieldDecl")]
    assert found, f"no declaration named {name}"
    seen, unique = set(), []
    for t in found:
        key = json.dumps(t, sort_keys=True)
        if key not in seen:
            seen.add(key)
            unique.append(t)
    return unique


def decl_type(doc: dict, name: str, kind: str = None, dependent: bool = None):
    found = decl_types(doc, name)
    if kind is not None:
        found = [t for t in found
                 if isinstance(t, dict) and t.get("kind") == kind]
    if dependent is not None:
        found = [t for t in found
                 if isinstance(t, dict)
                 and bool(t.get("isDependent", False)) == dependent]
    assert found, f"no {name} matching kind={kind} dependent={dependent}"
    return found[0]


def test_an_unqualified_builtin_is_a_bare_string(structured):
    assert decl_type(structured, "n") == "int"
    assert decl_type(structured, "mem")["pointee"] == "unsigned int"


def test_a_qualified_builtin_is_an_object(structured):
    # Never the string "const unsigned int": splitting a qualifier off a
    # spelling is the parsing the flag exists to remove.
    cu = decl_type(structured, "cu")
    assert cu["kind"] == "BuiltinType"
    assert cu["name"] == "unsigned int"
    assert cu["qualifiers"] == ["const"]


def test_a_pointer_carries_its_pointee(structured):
    pp = decl_type(structured, "pp")
    assert pp["kind"] == "PointerType"
    inner = pp["pointee"]
    assert inner["kind"] == "PointerType"
    assert inner["pointee"]["kind"] == "RecordType"
    assert inner["pointee"]["name"] == "Plain"


def test_a_reference_uses_pointee_too(structured):
    # clang's own accessor is getPointeeType() for pointers and both
    # reference kinds, so one field name keeps a consumer's recursion uniform.
    ref = decl_type(structured, "cplain")
    assert ref["kind"] == "LValueReferenceType"
    assert ref["pointee"]["qualifiers"] == ["const"]
    assert ref["pointee"]["name"] == "Plain"


def test_a_top_level_pointer_qualifier_sits_on_the_pointer(structured):
    cp = decl_type(structured, "cp")
    assert cp["kind"] == "PointerType"
    assert cp["qualifiers"] == ["const"]
    assert cp["pointee"] == "int"


def test_a_resolved_specialisation_is_folded_to_its_record(structured):
    # The consumer wanted the record, not the route to it: no
    # TemplateSpecializationType in between, and the template arguments
    # reported once, in the declaration's own form (the value 2, not "2U").
    key = decl_type(structured, "key", "PointerType", dependent=False)
    assert key["qualType"] == "Key<2U> *", "the spelling as written is kept"
    record = key["pointee"]
    assert record["kind"] == "RecordType"
    assert record["name"] == "Key"
    assert record["templateArgs"] == [
        {"kind": "TemplateArgument", "argKind": "integral", "value": 2}]


def test_the_record_type_joins_to_the_declaration_by_id(structured_with_ids):
    key = decl_type(structured_with_ids, "key", "PointerType",
                    dependent=False)
    record_id = key["pointee"]["id"]
    specs = [n for n in walk(structured_with_ids)
             if n.get("kind") == "ClassTemplateSpecializationDecl"
             and n.get("name") == "Key"]
    assert record_id in {s["id"] for s in specs}


def test_a_typedef_is_kept_with_its_name(structured):
    # Consumers key on typedef names -- the CUDA vector types among them --
    # so this one piece of sugar is not folded away.
    u = decl_type(structured, "u")
    assert u["kind"] == "TypedefType"
    assert u["name"] == "uptr"
    assert u["desugared"] == {"kind": "PointerType",
                              "qualType": "unsigned int *",
                              "pointee": "unsigned int"}


def test_an_enum_names_its_declaration(structured):
    c = decl_type(structured, "c")
    assert c["kind"] == "EnumType"
    assert c["name"] == "Colour"


def test_a_constant_array_carries_element_and_size(structured):
    data = decl_type(structured, "data", "ConstantArrayType")
    assert data["elementType"] == "unsigned int"
    assert data["size"] == 2


def test_a_dependent_array_carries_the_parameter_its_extent_names(structured):
    data = decl_type(structured, "data", "DependentSizedArrayType")
    assert data["isDependent"] is True
    assert data["sizeExpr"] == {"kind": "NonTypeTemplateParmDecl",
                                "name": "ipk", "depth": 0, "index": 0}


def test_a_dependent_specialisation_keeps_its_template_and_arguments(
        structured):
    # Nothing to fold to: the specialisation does not exist yet. The argument
    # is a reference to the parameter, in the shape every other template
    # argument has.
    key = decl_type(structured, "key", "PointerType", dependent=False)
    pattern = decl_type(structured, "key", "PointerType", dependent=True)
    spec = pattern["pointee"]
    assert spec["kind"] == "TemplateSpecializationType"
    assert spec["templateName"] == "Key"
    assert spec["templateArgs"][0]["argKind"] == "expression"
    assert key["pointee"]["kind"] == "RecordType", "the instantiation folds"


def test_a_template_parameter_carries_name_depth_and_index(structured):
    item = decl_type(structured, "item")
    assert item["kind"] == "TemplateTypeParmType"
    assert (item["name"], item["depth"], item["index"]) == ("T", 0, 0)


def test_the_old_flag_is_accepted_and_changes_nothing(structured):
    # faial passes it on every call; an older caller must keep working.
    assert dump("--structured-types") == structured
