"""Tests for the per-global ``mutated`` flag (feat.md).

``c-to-json`` emits ``"mutated": <bool>`` on every file-scope ``VarDecl``. It
is ``false`` only when a whole-translation-unit analysis proves every
reference to the global is a pure read; otherwise it is ``true``. The flag is
a sound over-approximation: a spurious ``true`` only costs precision, while a
spurious ``false`` would be unsound, so the analysis errs toward ``true``.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURES = Path(__file__).parent / "fixtures"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"


def _walk(node):
    if isinstance(node, dict):
        yield node
        for v in node.values():
            yield from _walk(v)
    elif isinstance(node, list):
        for v in node:
            yield from _walk(v)


def mutated_flags(fixture_name: str, lang: str) -> dict[str, bool]:
    """Return ``{global name -> mutated bool}`` for a fixture file."""
    cp = subprocess.run(
        [str(C_TO_JSON), str(FIXTURES / fixture_name), "--", "-x", lang],
        capture_output=True,
        text=True,
        check=True,
    )
    doc = json.loads(cp.stdout)
    return {
        n["name"]: n["mutated"]
        for n in _walk(doc)
        if n.get("kind") == "VarDecl" and "mutated" in n and "name" in n
    }


def test_c_global_mutability():
    flags = mutated_flags("global_mutability.c", "c")

    # Written one way or another -> mutated.
    assert flags["accumulated"] is True     # compound assignment
    assert flags["counter"] is True         # increment
    assert flags["assigned"] is True        # plain assignment
    assert flags["addr_escapes"] is True    # address passed to a writer
    assert flags["arr_written"] is True     # array element write
    assert flags["pt_written"] is True      # struct member write (aggregate)
    assert flags["sensor"] is True          # volatile: may change externally

    # Only ever read (or const, or unused) -> not mutated.
    assert flags["constant_like"] is False
    assert flags["const_global"] is False
    assert flags["read_only"] is False
    assert flags["arr_read"] is False
    assert flags["pt_read"] is False
    assert flags["only_sizeof"] is False
    assert flags["never_used"] is False


def test_cpp_reference_precision():
    flags = mutated_flags("global_mutability.cpp", "c++")

    assert flags["by_nonconst_ref"] is True  # bound to int&

    # constexpr, by-value, and const-reference bindings are all pure reads.
    assert flags["kConstexpr"] is False
    assert flags["by_value"] is False
    assert flags["by_const_ref"] is False
    assert flags["min_arg"] is False         # template const T& (min-style)
    assert flags["ctor_const_ref"] is False  # constructor const int&


def test_extern_globals_are_conservatively_mutated():
    """A global not defined in this TU may be written by another TU, so a
    single-TU tool must mark it mutated (feat-mutability-addendum.md)."""
    flags = mutated_flags("global_mutability_extern.c", "c")

    assert flags["ext_read_only"] is True  # declared here, defined elsewhere
    assert flags["ext_written"] is True    # declared elsewhere, written here

    # A definition present in this TU (including via a forward decl) and only
    # read is analysable and immutable.
    assert flags["defined_here"] is False
    assert flags["static_ro"] is False
    assert flags["fwd"] is False


def test_flag_is_only_on_file_scope_vars():
    """Function-local variables must not carry the flag — only globals do."""
    cp = subprocess.run(
        [str(C_TO_JSON), str(FIXTURES / "global_mutability.c"), "--", "-x", "c"],
        capture_output=True,
        text=True,
        check=True,
    )
    doc = json.loads(cp.stdout)

    locals_seen = [
        n
        for n in _walk(doc)
        if n.get("kind") == "VarDecl" and n.get("name") == "local_tmp"
    ]
    assert locals_seen, "expected the local `local_tmp` VarDecl in the dump"
    for n in locals_seen:
        assert "mutated" not in n, "a function-local must not carry `mutated`"

    # Sanity: the file-scope global's full VarDecl dump does carry it. (Bare
    # `referencedDecl` stubs inside DeclRefExprs are name/type only and are
    # expected to lack it, so this only needs one node to match.)
    assert any(
        "mutated" in n
        for n in _walk(doc)
        if n.get("kind") == "VarDecl" and n.get("name") == "accumulated"
    )
