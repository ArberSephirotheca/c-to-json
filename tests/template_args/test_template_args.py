"""Tests for template arguments as structure rather than as a spelling.

Two places used to hand a consumer a string that clang had built
structurally, leaving it to parse back what the dump already knew.

``qualifier`` gives each enclosing scope as clang prints it, so a class
template specialisation arrives with its arguments baked into the component:
``["Tpl<int>", "In"]``. A consumer that wants the template being specialised
has to find the argument list inside the string, and it has to match brackets
to do it -- cutting at the first ``<`` turns ``Tpl<int>::In`` into ``Tpl``,
which is a different type. ``qualifierParts`` carries the same scopes as
objects: a ``name``, and ``templateArgs`` when the component has them.

A ``ClassTemplateSpecializationDecl`` reported no arguments at all, though a
``FunctionDecl`` specialisation has reported ``templateArgs`` all along. It
now reports them, in that same shape.

Structure rather than a better parser, because the strings cannot be repaired.
One type reaches a consumer under two spellings depending on whether an
argument left to its default was written::

    {"qualType":          "Acc<float, 1, Res, long>",
     "desugaredQualType": "Acc<float, 1, Res>"}

Neither string says that ``long`` is the default for the fourth parameter, so
no string handling makes them equal. ``getTemplateArgs()`` is the resolved
list with the defaults filled in, so the structured arguments are one list for
both spellings -- asserted below, against a fixture that writes the type both
ways.

The same list reaches a *type* that names a specialization -- the type of a
parameter, a field, a variable, a return. It carries the specialisation's key
in the fields its declaration node uses, ``name`` / ``qualifier`` /
``qualifierParts`` / ``templateArgs``, so the two are compared as they stand
with neither side printed. Sugar is resolved first, the way
``desugaredQualType`` already does, so a typedef and an alias template give
the list of what they expand to. A pointer to a specialisation names none,
and neither does a dependent type inside a template pattern. A return type
had no field of its own to carry any of this and now has one, ``returnType``.

The printed ``qualifier`` is untouched and still written beside the structured
form, so reading the structure is a choice and not a migration.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURES = Path(__file__).parent / "fixtures"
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
        [
            str(C_TO_JSON),
            str(FIXTURES / "template_args.cpp"),
            "--",
            "-x", "c++",
            "-std=c++17",
        ],
        capture_output=True,
        text=True,
        check=True,
    )
    return json.loads(cp.stdout)


def nodes(doc, kind: str, name: str | None = None) -> list[dict]:
    """Declaration nodes proper. ``range`` drops the bare declaration
    references, which repeat a node's kind and name without its fields."""
    return [
        n for n in walk(doc)
        if n.get("kind") == kind and "range" in n
        and (name is None or n.get("name") == name)
    ]


def sole(found: list[dict], what: str) -> dict:
    assert len(found) == 1, f"expected one {what}, got {len(found)}"
    return found[0]


# The fields a specialisation is keyed on, wherever it appears: on its own
# declaration node, and on a type that names it. Both sides carry the same
# ones, so the key is taken as it stands rather than assembled.
KEY = ("name", "qualifier", "qualifierParts", "templateArgs")


def key(n: dict) -> dict:
    return {k: n[k] for k in KEY if k in n}


def parm_types(doc, fn: str) -> dict:
    """The type of each parameter of ``fn``, by parameter name."""
    f = sole(nodes(doc, "FunctionDecl", fn), f"function {fn}")
    return {p["name"]: p["type"] for p in f.get("inner", [])
            if p.get("kind") == "ParmVarDecl"}


def sole_parm_type(doc, fn: str):
    return sole(list(parm_types(doc, fn).values()), f"parameter of {fn}")


def instantiated_m(doc) -> dict:
    """``Acc<float, 1, Res>::m``, the declaration rather than a call of it.

    ``nodes`` drops the bare references a call to it leaves behind, which
    repeat its name and qualifier; the qualifier drops the uninstantiated
    pattern, whose own is ``["Acc"]``.
    """
    return sole([n for n in nodes(doc, "CXXMethodDecl", "m")
                 if n.get("qualifier") == ["Acc<float, 1, Res>"]],
                "method Acc<float, 1, Res>::m")


def qualified(doc) -> list[dict]:
    """Declarations carrying a qualifier. A record type carries one too, in
    the same fields; ``qualType`` is what marks a type object, and those are
    left out here, where the question is about the declarations."""
    return [n for n in walk(doc) if "qualifier" in n and "qualType" not in n]


def by_qualifier(doc, printed: list[str]) -> list[dict]:
    return [n for n in qualified(doc) if n["qualifier"] == printed]


def specializations(doc, name: str) -> list[dict]:
    """The defined specialisations of ``name``.

    A use that does not need the type complete leaves an undefined
    specialisation node beside it; the arguments are on both, but the
    definition is the node a consumer resolves a type to.
    """
    return [n for n in nodes(doc, "ClassTemplateSpecializationDecl", name)
            if n.get("completeDefinition")]


def specialization(doc, name: str) -> dict:
    return sole(specializations(doc, name), f"specialisation of {name}")


# --------------------------------------------------------------------------
# The structured qualifier, beside the printed one
# --------------------------------------------------------------------------


def test_every_qualifier_has_a_structured_form(doc):
    """The two arrays are parallel: same length, same order, always both.

    Asserted over every node in the dump that carries a qualifier, so a
    consumer reading only ``qualifierParts`` never has to fall back.
    """
    assert qualified(doc), "no qualified declaration in the fixture"
    for n in qualified(doc):
        parts = n.get("qualifierParts")
        assert parts is not None, f"{n.get('kind')} {n.get('name')}"
        assert len(parts) == len(n["qualifier"])


def test_the_component_name_is_the_spelling_without_the_arguments(doc):
    """``name`` plus the argument list is the printed component.

    This is what makes the two arrays readable together: the structure adds
    to the spelling, it does not restate it differently.
    """
    for n in qualified(doc):
        for printed, part in zip(n["qualifier"], n["qualifierParts"]):
            name = part["name"]
            assert printed.startswith(name)
            rest = printed[len(name):]
            assert rest == "" or rest.startswith("<"), printed
            assert bool(rest) == ("templateArgs" in part), printed


def test_translation_unit_scope_omits_both(doc):
    """Absence keeps meaning ``[]``, for the structured form too."""
    for n in walk(doc):
        if "qualifier" not in n:
            assert "qualifierParts" not in n


def test_a_scope_without_arguments_carries_only_a_name(doc):
    deep = sole(by_qualifier(doc, ["ns", "deeper"]), "record ns::deeper::Deep")
    assert deep["qualifierParts"] == [{"name": "ns"}, {"name": "deeper"}]


def test_a_scope_with_arguments_carries_the_template_and_the_arguments(doc):
    inner = sole(
        [n for n in by_qualifier(doc, ["Tpl<int>"]) if n.get("name") == "In"],
        "record Tpl<int>::In",
    )
    part = sole(inner["qualifierParts"], "component")
    assert part["name"] == "Tpl"
    assert [a["type"] for a in part["templateArgs"]] == ["int"]


# --------------------------------------------------------------------------
# The motivating case: the arguments cannot be cut out of the string
# --------------------------------------------------------------------------


def test_the_template_of_a_component_needs_no_bracket_matching(doc):
    """``Tpl<int>::In`` is where cutting at the first ``<`` goes wrong.

    The record is named ``In`` in the scope ``Tpl<int>``, and its key is the
    two joined. A consumer reading that key and cutting at the first ``<`` to
    reach the template is left with ``Tpl``, having thrown away the member as
    well as the argument. The structured form never looks inside a string:
    the scope is one component, with its own name and its own arguments.
    """
    inner = sole(
        [n for n in by_qualifier(doc, ["Tpl<int>"]) if n.get("name") == "In"],
        "record Tpl<int>::In",
    )
    spelling = "::".join(inner["qualifier"] + [inner["name"]])
    assert spelling == "Tpl<int>::In"
    assert spelling.split("<", 1)[0] == "Tpl", "the wrong answer, for the record"

    part = sole(inner["qualifierParts"], "component")
    assert (part["name"], inner["name"]) == ("Tpl", "In")
    assert [a["type"] for a in part["templateArgs"]] == ["int"]


def test_two_instantiations_stay_apart_structurally(doc):
    """``Tpl<int>::In`` and ``Tpl<float>::In`` share every name they carry."""
    ints = sole(
        [n for n in by_qualifier(doc, ["Tpl<int>"]) if n.get("name") == "In"],
        "record Tpl<int>::In",
    )
    floats = sole(
        [n for n in by_qualifier(doc, ["Tpl<float>"]) if n.get("name") == "In"],
        "record Tpl<float>::In",
    )
    assert ints["name"] == floats["name"]
    assert [p["name"] for p in ints["qualifierParts"]] == \
           [p["name"] for p in floats["qualifierParts"]]
    assert ints["qualifierParts"] != floats["qualifierParts"]
    assert ints["qualifierParts"][0]["templateArgs"][0]["type"] == "int"
    assert floats["qualifierParts"][0]["templateArgs"][0]["type"] == "float"


# --------------------------------------------------------------------------
# An argument is tagged by its kind
# --------------------------------------------------------------------------


def test_each_argument_says_what_kind_of_thing_it_is(doc):
    """``float``, ``1`` and ``Res`` are three kinds, not three strings.

    Every argument node calls itself a ``TemplateArgument``; ``argKind`` is
    what separates them, so the ``name`` of a template argument is not read
    as the ``name`` of anything else.
    """
    args = specialization(doc, "Acc")["templateArgs"]
    assert [a["argKind"] for a in args] == \
           ["type", "integral", "template", "type"]
    assert args[0]["type"] == "float"
    assert args[1]["value"] == 1
    assert args[2]["name"] == "Res"


def test_a_declaration_argument_names_the_declaration(doc):
    """``Ptr<&g>`` prints an address; the argument holds the variable."""
    args = specialization(doc, "Ptr")["templateArgs"]
    arg = sole(args, "argument")
    assert arg["argKind"] == "declaration"
    assert arg["decl"]["name"] == "g"
    assert arg["decl"]["kind"] == "VarDecl"


def test_a_pack_argument_holds_its_elements(doc):
    """One parameter pack is one argument, whatever it was given."""
    arg = sole(specialization(doc, "Pack")["templateArgs"], "argument")
    assert arg["argKind"] == "pack"
    assert [e["argKind"] for e in arg["inner"]] == ["type", "type"]
    assert [e["type"] for e in arg["inner"]] == ["int", "float"]


# --------------------------------------------------------------------------
# The specialisation's own arguments
# --------------------------------------------------------------------------


def test_a_class_template_specialization_reports_its_arguments(doc):
    """Both instantiations of ``Tpl``, each with what it was given."""
    tpls = specializations(doc, "Tpl")
    assert len(tpls) == 2, "one instantiation per argument"
    assert {tuple((a["argKind"], a["type"]) for a in t["templateArgs"])
            for t in tpls} == {(("type", "int"),), (("type", "float"),)}


def test_the_record_and_the_function_report_them_in_one_shape(doc):
    """The function's list is the one that already existed; the record's is
    the same objects, so a consumer reads both with one piece of code."""
    fn = sole(
        [n for n in nodes(doc, "FunctionDecl", "fn") if "templateArgs" in n],
        "specialisation of fn",
    )
    assert fn["templateArgs"] in [t["templateArgs"]
                                  for t in specializations(doc, "Tpl")]


def test_the_name_of_a_specialization_stays_unqualified(doc):
    """The field is additive: consumers keying on ``name`` still find it."""
    assert specialization(doc, "Acc")["name"] == "Acc"


# --------------------------------------------------------------------------
# Why structure and not a better parser: the defaulted argument
# --------------------------------------------------------------------------


def alias_type(doc, name: str) -> dict:
    return sole(nodes(doc, "TypeAliasDecl", name), f"alias {name}")["type"]


def test_the_two_spellings_of_one_type_do_not_compare_equal(doc):
    """Baseline. ``Written`` and ``Elided`` are the same type.

    The fixture writes the defaulted fourth argument once and leaves it out
    once. Whether an argument was written survives into the spelling -- and
    neither string carries the fact that ``long`` is the default, so nothing
    a consumer can do to the strings brings them together.
    """
    written, elided = alias_type(doc, "Written"), alias_type(doc, "Elided")
    assert written["qualType"] == "Acc<float, 1, Res, long>"
    assert elided["qualType"] == "Acc<float, 1, Res>"
    assert written["qualType"] != elided["qualType"]


def test_the_printed_spelling_drops_an_argument_left_to_its_default(doc):
    """The qualifier prints what clang prints, three arguments of four."""
    member = instantiated_m(doc)
    assert member["qualifier"] == ["Acc<float, 1, Res>"]


def test_the_structured_arguments_keep_it(doc):
    """...and the structure beside it has all four, the fourth spelled out.

    This is the whole reason for the field: the resolved list is the same
    list whichever way the type was written, so it is a key and the spelling
    is not.
    """
    member = instantiated_m(doc)
    args = sole(member["qualifierParts"], "component")["templateArgs"]
    assert len(args) == 4
    assert args[3] == {"kind": "TemplateArgument", "argKind": "type",
                       "type": "long"}
    # The specialisation itself says the same thing, so a consumer that
    # resolves either spelling to the declaration gets the one list.
    assert specialization(doc, "Acc")["templateArgs"] == args


# --------------------------------------------------------------------------
# The same list on a type, not only on a declaration
# --------------------------------------------------------------------------


def test_a_type_that_names_a_specialization_carries_its_arguments(doc):
    """A parameter of a template type says which specialisation it is."""
    ty = sole_parm_type(doc, "by_elided")
    assert ty["name"] == "Acc"
    assert [a["argKind"] for a in ty["templateArgs"]] == \
           ["type", "integral", "template", "type"]


def test_the_type_and_the_declaration_key_identically(doc):
    """The whole point: the two sides are compared as they stand.

    The type of a variable and the record that declares its members carry
    the same fields with the same contents, so neither has to be printed to
    be matched against the other.
    """
    assert key(sole_parm_type(doc, "by_elided")) == \
           key(specialization(doc, "Acc"))


def test_four_spellings_of_one_type_yield_one_list(doc):
    """Written, elided, through a typedef, through an alias template.

    Four printed spellings, no two of which compare equal -- an alias
    template puts a third name on the type, and whether the defaulted
    argument was written survives into the rest. One structured key.
    """
    tys = [sole_parm_type(doc, f)
           for f in ("by_alias", "by_written", "by_elided", "by_typedef")]
    # The typedef is the one piece of sugar kept, under its own name; the
    # record it stands for is one step down.
    assert tys[3]["kind"] == "TypedefType" and tys[3]["name"] == "Elided"
    assert [t["qualType"] for t in tys] == [
        "Alias<float, 1, Res>",
        "Acc<float, 1, Res, long>",
        "Acc<float, 1, Res>",
        "Elided",
    ]
    assert len({t["qualType"] for t in tys}) == 4, "four spellings"
    tys[3] = tys[3]["desugared"]
    assert all(key(t) == key(tys[0]) for t in tys), "one list"
    assert len(tys[0]["templateArgs"]) == 4, "the default filled in"


def test_the_scopes_come_with_it(doc):
    """A specialisation in a namespace: the type carries the scopes its
    declaration carries, in the same two fields."""
    ty = sole_parm_type(doc, "by_scoped")
    assert ty["qualifier"] == ["ns"]
    assert ty["qualifierParts"] == [{"name": "ns"}]
    assert key(ty) == key(specialization(doc, "Q"))


def test_a_field_and_a_variable_carry_it(doc):
    """The other places a type appears, keyed the same way."""
    field = sole([n for n in walk(doc)
                  if n.get("kind") == "FieldDecl"
                  and n.get("name") == "Holder_h"], "field Holder::Holder_h")
    local = sole([n for n in walk(doc)
                  if n.get("kind") == "VarDecl" and n.get("name") == "v"
                  and "range" in n], "local v")
    spec = key(specialization(doc, "Acc"))
    assert key(field["type"]) == spec
    assert key(local["type"]) == spec


def test_the_return_type_is_written_on_its_own(doc):
    """It was the one place the structure could not reach.

    A return type used to appear only inside the printed function type,
    where it is a substring; ``returnType`` gives it a type of its own, and
    with it everything a type carries.
    """
    fn = sole(nodes(doc, "FunctionDecl", "returns_one"), "returns_one")
    assert fn["type"]["qualType"] == "Acc<float, 1, Res> ()", "unchanged"
    assert key(fn["returnType"]) == key(specialization(doc, "Acc"))
    assert sole(nodes(doc, "FunctionDecl", "by_elided"),
                "by_elided")["returnType"] == "void"


def test_a_pointer_to_one_names_it_on_its_pointee(doc):
    """The type spelled there is the pointer, and the key is one level down.

    Arguments written on the pointer itself would describe something other
    than the type; on the pointee they describe exactly what it points at.
    """
    ty = sole_parm_type(doc, "by_pointer")
    assert ty["kind"] == "PointerType"
    assert not any(k in ty for k in KEY), "the pointer names nothing"
    assert key(ty["pointee"]) == key(specialization(doc, "Acc"))


def test_a_dependent_type_names_none(doc):
    """Inside a template pattern no specialisation exists yet.

    There is no resolved argument list to report. What is reported instead
    is the template and the arguments as written, under ``templateName``
    rather than ``name``, so it never poses as a specialisation's key.
    """
    ty = sole_parm_type(doc, "dependent")
    assert ty["kind"] == "TemplateSpecializationType"
    assert ty["isDependent"] is True
    assert ty["templateName"] == "Acc"
    assert "name" not in ty


def test_a_type_that_names_nothing_carries_no_key(doc):
    """A pointer to a builtin: structure, and nothing to join on."""
    ty = parm_types(doc, "use_fn")["p"]
    assert ty == {"kind": "PointerType", "qualType": "int *",
                  "pointee": "int"}


# --------------------------------------------------------------------------
# The printed form stays
# --------------------------------------------------------------------------


def test_the_printed_qualifier_is_untouched(doc):
    """An existing consumer sees exactly what it saw before."""
    for n in qualified(doc):
        assert all(isinstance(c, str) for c in n["qualifier"])
    assert by_qualifier(doc, ["Tpl<int>"]), "the printed spelling is still there"
    assert by_qualifier(doc, ["ns", "deeper"])
