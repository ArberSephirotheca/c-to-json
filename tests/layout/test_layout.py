"""Tests for a record's layout: ``size`` and ``align``, and ``offsetBits``.

A consumer that reads one buffer through more than one type has to know where
a member sits. The fields arrive in declaration order with their types, and
that does not answer it: the padding between them is the target ABI's to
decide, not the source's. Read off the types alone, ``struct S { char c; int
n; double d[2]; }`` puts ``n`` at byte 1 and ``d`` at byte 5 and is 21 bytes
long; the ABI puts them at 4 and 8 and makes it 24. Nothing in the dump
carried the difference.

A complete record now carries ``size`` and ``align`` in bytes, and each
``FieldDecl`` under it carries ``offsetBits``. Bits, because that is the only
unit in which a bit-field has an offset at all -- ``unsigned lo : 3; unsigned
hi : 5;`` sit at 0 and 3 inside one byte -- and a consumer wanting bytes
divides by eight. The record's own two are whole bytes in every case.

Where there is no layout to ask for, nothing is written rather than a zero: a
forward declaration, a class template's pattern, and anything dependent
inside one. Each specialisation is laid out on its own, and two of them
differ.

The target is pinned to x86-64 Linux so the numbers are exact wherever the
suite runs; they are the ones the C program in the request prints.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURES = Path(__file__).parent / "fixtures"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"

TARGET = "--target=x86_64-unknown-linux-gnu"
RECORD_KINDS = ("RecordDecl", "CXXRecordDecl",
                "ClassTemplateSpecializationDecl")


def walk(node):
    if isinstance(node, dict):
        yield node
        for v in node.values():
            yield from walk(v)
    elif isinstance(node, list):
        for v in node:
            yield from walk(v)


def dump(fixture: str, lang: str) -> dict:
    cp = subprocess.run(
        [str(C_TO_JSON), str(FIXTURES / fixture), "--", "-x", lang, TARGET],
        capture_output=True, text=True, check=True,
    )
    return json.loads(cp.stdout)


@pytest.fixture(scope="module")
def cxx() -> dict:
    return dump("layout.cpp", "c++")


@pytest.fixture(scope="module")
def c() -> dict:
    return dump("layout.c", "c")


def sole(found: list, what: str):
    assert len(found) == 1, f"expected one {what}, got {len(found)}"
    return found[0]


def record(doc, name: str, defined: bool = True) -> dict:
    """The record ``name``, as a node rather than a reference.

    A record declared and later defined appears twice; ``defined`` picks
    which one is wanted.
    """
    return sole([n for n in walk(doc)
                 if n.get("kind") in RECORD_KINDS and n.get("name") == name
                 and "range" in n and not n.get("isImplicit")
                 and bool(n.get("completeDefinition")) == defined],
                f"record {name}")


def fields(rec: dict) -> dict:
    return {f["name"]: f for f in rec.get("inner", [])
            if f.get("kind") == "FieldDecl"}


def offsets(rec: dict) -> dict:
    return {n: f.get("offsetBits") for n, f in fields(rec).items()}


def specialization(doc, name: str, arg: str) -> dict:
    return sole([n for n in walk(doc)
                 if n.get("kind") == "ClassTemplateSpecializationDecl"
                 and n.get("name") == name and "range" in n
                 and [a.get("type") for a in n.get("templateArgs", [])] == [arg]
                 and n.get("completeDefinition")],
                f"{name}<{arg}>")


# --------------------------------------------------------------------------
# The request's example
# --------------------------------------------------------------------------


def test_the_record_carries_its_size_and_alignment(cxx):
    assert (record(cxx, "S")["size"], record(cxx, "S")["align"]) == (24, 8)
    assert (record(cxx, "T")["size"], record(cxx, "T")["align"]) == (16, 4)


def test_each_field_carries_its_offset(cxx):
    assert offsets(record(cxx, "S")) == {"c": 0, "n": 32, "d": 64}
    assert offsets(record(cxx, "T")) == {"a": 0}


def test_the_answer_is_not_the_one_the_types_give(cxx):
    """Baseline. The padding is what the dump could not express.

    Laying S out by summing what each field's type takes -- 1, 4, 16 -- puts
    n at byte 1 and d at byte 5 and ends at 21. Every one of those is wrong,
    and the source says nothing that would correct them.
    """
    s = record(cxx, "S")
    naive, sizes = {}, {"c": 1, "n": 4, "d": 16}
    at = 0
    for name in ("c", "n", "d"):
        naive[name] = at * 8
        at += sizes[name]
    assert naive == {"c": 0, "n": 8, "d": 40}
    assert offsets(s) == {"c": 0, "n": 32, "d": 64}
    assert at == 21 and s["size"] == 24


# --------------------------------------------------------------------------
# The unit
# --------------------------------------------------------------------------


def test_a_bitfield_has_an_offset_only_in_bits(cxx):
    """Both fields are in byte 0, so bytes cannot tell them apart."""
    b = record(cxx, "B")
    assert offsets(b) == {"lo": 0, "hi": 3}
    assert {n: o // 8 for n, o in offsets(b).items()} == {"lo": 0, "hi": 0}
    assert (b["size"], b["align"]) == (4, 4)


def test_a_whole_byte_offset_divides_by_eight(cxx):
    """The other side of the unit: every non-bit-field lands on a byte."""
    for name in ("S", "T", "U", "P", "A"):
        for offset in offsets(record(cxx, name)).values():
            assert offset % 8 == 0, name


# --------------------------------------------------------------------------
# The rest of what the ABI decides
# --------------------------------------------------------------------------


def test_a_union_puts_every_member_at_zero(cxx):
    u = record(cxx, "U")
    assert offsets(u) == {"c": 0, "n": 0, "d": 0}
    assert (u["size"], u["align"]) == (8, 8)


def test_packing_removes_the_padding(cxx):
    """``#pragma pack(1)``: n at byte 1, and five bytes in total."""
    p = record(cxx, "P")
    assert offsets(p) == {"c": 0, "n": 8}
    assert (p["size"], p["align"]) == (5, 1)


def test_an_alignment_that_was_asked_for_is_reported(cxx):
    """``alignas(16)`` drags the size with it: one int, sixteen bytes."""
    a = record(cxx, "A")
    assert (a["size"], a["align"]) == (16, 16)
    assert offsets(a) == {"x": 0}


def test_an_empty_class_is_not_zero_bytes(cxx):
    e = record(cxx, "E")
    assert (e["size"], e["align"]) == (1, 1)
    assert offsets(e) == {}


# --------------------------------------------------------------------------
# Where there is no layout
# --------------------------------------------------------------------------


def test_a_forward_declaration_carries_nothing(cxx):
    fwd = record(cxx, "Fwd", defined=False)
    assert "size" not in fwd and "align" not in fwd


def test_an_uninstantiated_template_carries_nothing(cxx):
    """Its padding follows the argument, so there is nothing to report."""
    pattern = sole([n for n in walk(cxx)
                    if n.get("kind") == "CXXRecordDecl"
                    and n.get("name") == "Tpl" and "range" in n
                    and n.get("completeDefinition")
                    and any(f.get("type", {}).get("qualType") == "X"
                            for f in fields(n).values())],
                   "the pattern of Tpl")
    assert "size" not in pattern and "align" not in pattern
    assert offsets(pattern) == {"x": None, "c": None}


def test_a_dependent_record_inside_one_carries_nothing(cxx):
    """The same fact one scope down."""
    nested = sole([n for n in walk(cxx)
                   if n.get("kind") == "CXXRecordDecl"
                   and n.get("name") == "Nested" and "range" in n
                   and n.get("completeDefinition")], "Tpl<X>::Nested")
    assert "size" not in nested
    assert offsets(nested) == {"y": None}


def test_each_specialisation_is_laid_out_on_its_own(cxx):
    """Two of them, differing in both size and offsets -- which is why the
    specialisation is the node that carries a layout and the template is
    not."""
    char_, double_ = (specialization(cxx, "Tpl", a) for a in ("char", "double"))
    assert (char_["size"], char_["align"]) == (2, 1)
    assert offsets(char_) == {"x": 0, "c": 8}
    assert (double_["size"], double_["align"]) == (16, 8)
    assert offsets(double_) == {"x": 0, "c": 64}


# --------------------------------------------------------------------------
# C, which reaches the same code by another dispatch
# --------------------------------------------------------------------------


def test_c_records_carry_the_same_numbers(c):
    """A RecordDecl rather than a CXXRecordDecl, and the same ABI."""
    assert (record(c, "S")["size"], record(c, "S")["align"]) == (24, 8)
    assert offsets(record(c, "S")) == {"c": 0, "n": 32, "d": 64}
    assert offsets(record(c, "B")) == {"lo": 0, "hi": 3}
    assert offsets(record(c, "U")) == {"c": 0, "n": 0, "d": 0}
    assert record(c, "T")["size"] == 16


def test_a_c_forward_declaration_carries_nothing(c):
    fwd = record(c, "Fwd", defined=False)
    assert "size" not in fwd and "align" not in fwd
