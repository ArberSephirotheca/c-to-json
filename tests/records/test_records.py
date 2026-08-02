"""Tests for naming a record whose tag is anonymous but which a typedef names.

``typedef struct { ... } Buf;`` gives the ``RecordDecl`` no ``DeclName``, so the
ordinary name path writes nothing -- while clang spells the record ``Buf``
everywhere else in the same dump, in every spelling of its type and in its
implicit members. c-to-json writes that name onto the record too, both on the
definition and on bare references to it, so a consumer keying records by name
finds the one that carries the fields.

The fallback is ``TagDecl::getTypedefNameForAnonDecl``, which returns nothing
for a record no typedef names; that case keeps the plain clang behaviour of
emitting no ``name`` at all.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURES = Path(__file__).parent / "fixtures"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"

RECORD_KINDS = ("RecordDecl", "CXXRecordDecl")


def _walk(node):
    if isinstance(node, dict):
        yield node
        for v in node.values():
            yield from _walk(v)
    elif isinstance(node, list):
        for v in node:
            yield from _walk(v)


def dump(fixture_name: str, lang: str, ids: bool = False):
    argv = [str(C_TO_JSON), str(FIXTURES / fixture_name)]
    if ids:
        argv.append("--print-id")
    argv += ["--", "-x", lang]
    cp = subprocess.run(argv, capture_output=True, text=True, check=True)
    return json.loads(cp.stdout)


def definitions(doc) -> dict[str, dict]:
    """Return ``{sole field name -> record definition node}``.

    Keying on the field rather than on the record's name is what lets the
    anonymous record be found at all: its name is the thing under test.
    """
    out = {}
    for n in _walk(doc):
        if n.get("kind") not in RECORD_KINDS or not n.get("completeDefinition"):
            continue
        fields = [i.get("name") for i in n.get("inner", [])
                  if i.get("kind") == "FieldDecl"]
        if len(fields) == 1 and fields[0] in ("a", "b", "c"):
            out[fields[0]] = n
    return out


def typedef_target(doc, name: str) -> dict:
    """The bare decl ref a typedef's ``RecordType`` points at."""
    for n in _walk(doc):
        if n.get("kind") == "TypedefDecl" and n.get("name") == name:
            for inner in n.get("inner", []):
                if inner.get("kind") == "RecordType":
                    return inner["decl"]
    raise AssertionError(f"no TypedefDecl {name!r} over a RecordType")


# The fixture is one .c file parsed both ways, so each assertion covers the
# C `RecordDecl` path and the C++ `CXXRecordDecl` path, which reaches the same
# code through VisitCXXRecordDecl.
LANGS = ("c", "c++")


def test_anonymous_tag_takes_the_typedef_name():
    for lang in LANGS:
        doc = dump("anon_typedef.c", lang)
        assert definitions(doc)["a"].get("name") == "Buf", lang
        assert typedef_target(doc, "Buf").get("name") == "Buf", lang


def test_tagged_record_is_unaffected():
    for lang in LANGS:
        doc = dump("anon_typedef.c", lang)
        assert definitions(doc)["b"].get("name") == "Tagged", lang
        assert typedef_target(doc, "Tagged").get("name") == "Tagged", lang


def test_record_with_no_name_anywhere_stays_unnamed():
    # No typedef names it, so there is nothing to fall back to and the node
    # keeps clang's behaviour of carrying no `name` key at all.
    for lang in LANGS:
        assert "name" not in definitions(dump("anon_typedef.c", lang))["c"], lang


def test_definition_and_bare_ref_name_the_same_decl():
    # Guards against naming a *different* record that happens to match: under
    # --print-id the two nodes must carry one id.
    for lang in LANGS:
        doc = dump("anon_typedef.c", lang, ids=True)
        assert definitions(doc)["a"]["id"] == typedef_target(doc, "Buf")["id"], lang
