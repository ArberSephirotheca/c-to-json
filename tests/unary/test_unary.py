"""``++`` and ``--`` say whether they are prefix or postfix.

Both forms print the same opcode, and ``a[i++]`` writes ``a[i]`` where
``a[++i]`` writes ``a[i + 1]``. ``isPostfix`` is on every increment and
decrement, false included, so its absence means an older dump; other unary
operators do not carry it.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURE = Path(__file__).parent / "fixtures" / "incdec.c"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"


def walk(node):
    if isinstance(node, dict):
        yield node
        for v in node.values():
            yield from walk(v)
    elif isinstance(node, list):
        for v in node:
            yield from walk(v)


def test_increment_and_decrement_say_which_side():
    cp = subprocess.run([str(C_TO_JSON), str(FIXTURE), "--"],
                        capture_output=True, text=True, check=True)
    ops = [(n["opcode"], n.get("isPostfix"))
           for n in walk(json.loads(cp.stdout))
           if n.get("kind") == "UnaryOperator"]
    assert ops == [("++", True), ("++", False), ("--", True), ("--", False),
                   ("-", None)]
