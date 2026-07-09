"""Helpers for the launch-parameter test suite.

Each test invokes the locally-built ``c-to-json`` binary on a fixture .cu
file under ``fixtures/``, parses the JSON, and asserts on small lossy
abstractions of LaunchParam slots — the set of names referenced via
``DeclRefExpr`` and the set of ``IntegerLiteral`` values reachable from a
subtree. Sets are deliberately coarse: stable across structural noise
(``ImplicitCastExpr``, ``ParenExpr``, source ranges) and across LLVM
versions, while still sharp enough to catch identifier-erasure bugs.
"""
from __future__ import annotations

import json
import subprocess
from dataclasses import dataclass, field
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURES = Path(__file__).parent / "fixtures"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"
DIST_INCLUDE = REPO_ROOT / "dist-include"


@dataclass(frozen=True)
class Slot:
    """Lossy abstraction of an AST subtree.

    ``refs`` is the set of names referenced via ``DeclRefExpr`` anywhere
    in the subtree. ``ints`` is the set of ``IntegerLiteral.value``
    strings (kept as strings — that's what the JSON carries, and it
    sidesteps signed/unsigned and >64-bit issues).
    """

    refs: frozenset[str] = field(default_factory=frozenset)
    ints: frozenset[str] = field(default_factory=frozenset)


def _walk_kind(node, kind: str):
    """Yield every dict in ``node`` (recursively) whose ``kind`` matches."""
    if isinstance(node, dict):
        if node.get("kind") == kind:
            yield node
        for v in node.values():
            yield from _walk_kind(v, kind)
    elif isinstance(node, list):
        for v in node:
            yield from _walk_kind(v, kind)


def slot_of(node) -> Slot:
    """Build the lossy abstraction over an AST subtree (or ``None``)."""
    if node is None:
        return Slot()
    refs = frozenset(
        n["referencedDecl"]["name"]
        for n in _walk_kind(node, "DeclRefExpr")
        if n.get("referencedDecl", {}).get("name")
    )
    ints = frozenset(
        n["value"] for n in _walk_kind(node, "IntegerLiteral") if "value" in n
    )
    return Slot(refs=refs, ints=ints)


def find_launch_params(doc) -> list[dict]:
    """Return all ``LaunchParam`` dicts anywhere in the document."""
    return list(_walk_kind(doc, "LaunchParam"))


def find_warnings(doc) -> list[dict]:
    """Return all ``LaunchParamWarning`` dicts anywhere in the document."""
    return list(_walk_kind(doc, "LaunchParamWarning"))


def find_kind(node, kind: str) -> list[dict]:
    """Return every dict of the given ``kind`` anywhere under ``node``."""
    return list(_walk_kind(node, kind))


def const_bindings_by_name(launch_param: dict) -> dict[str, dict]:
    """Map binding name -> ``ConstBinding`` dict for a ``LaunchParam``.

    The ``const_bindings`` slot wraps the list in a single named object
    whose ``inner`` array holds the bindings; this hides that shape.
    Returns ``{}`` when the slot is absent.
    """
    wrapper = launch_param.get("const_bindings")
    if not wrapper:
        return {}
    return {b["name"]: b for b in wrapper.get("inner", [])}


def binding_init_slot(binding: dict) -> Slot:
    """``Slot`` over a ``ConstBinding``'s init expression."""
    inner = binding.get("inner") or []
    return slot_of(inner[0] if inner else None)


def run_c_to_json(fixture_name: str, *, inline_ctor_fields: bool = False) -> dict:
    """Invoke ``c-to-json`` on ``fixtures/<fixture_name>`` and parse the JSON.

    Mirrors the flag set ``cu-to-json`` uses for CUDA sources, pointing at
    the in-tree ``dist-include/`` so the harness doesn't depend on
    ``make install``. ``inline_ctor_fields=True`` adds the
    ``-launch-params-inline-ctor-fields`` flag so launch-arg ``obj.field``
    references resolve through the struct's ctor member-init-list.
    """
    fixture_path = FIXTURES / fixture_name
    args = [
        str(C_TO_JSON),
        "-launch-params",
    ]
    if inline_ctor_fields:
        args.append("-launch-params-inline-ctor-fields")
    args += [
        str(fixture_path),
        "--",
        "-x", "cuda",
        "-nocudainc",
        "-nocudalib",
        "-I", str(DIST_INCLUDE),
        "-include", str(DIST_INCLUDE / "cuda.h"),
    ]
    cp = subprocess.run(args, capture_output=True, text=True, check=True)
    return json.loads(cp.stdout)
