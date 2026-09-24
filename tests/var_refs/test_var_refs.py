"""A reference to a variable says which variable it is.

A ``DeclRefExpr``'s ``referencedDecl`` used to carry only kind, name and
type, so a reference to ``S::value`` and one to a local ``value`` were the
same three fields. A consumer reading ``for (j = 0; j < S::value; j++)`` in a
function that also declares ``int value = 0;`` took the bound for the local.

Now a reference to a variable carries the variable's enclosing scopes, as
``qualifier`` / ``qualifierParts`` do for functions and records, with template
arguments; and ``isLocalVarDeclOrParm`` when the variable is local to a
function, which is what separates a local from a file-scope variable, since
neither has a qualifier.
"""
from __future__ import annotations

import json
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURE = Path(__file__).parent / "fixtures" / "var_refs.cpp"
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
def refs() -> list[dict]:
    cp = subprocess.run(
        [str(C_TO_JSON), str(FIXTURE), "--", "-x", "c++"],
        capture_output=True, text=True, check=True,
    )
    return [n["referencedDecl"] for n in walk(json.loads(cp.stdout))
            if n.get("kind") == "DeclRefExpr"
            and n["referencedDecl"].get("kind") in ("VarDecl", "ParmVarDecl")]


def ref(refs, name: str, qualifier=None) -> dict:
    found = [r for r in refs if r["name"] == name
             and r.get("qualifier") == qualifier]
    assert found, f"no reference to {name} with qualifier {qualifier}"
    return found[0]


def test_a_member_and_a_local_of_the_same_name_stay_apart(refs):
    member = ref(refs, "value", ["S"])
    local = ref(refs, "value")
    assert member["qualifierParts"] == [{"name": "S"}]
    assert "isLocalVarDeclOrParm" not in member
    assert local["isLocalVarDeclOrParm"] is True


def test_each_specialisation_is_its_own_variable(refs):
    member = ref(refs, "value", ["StaticLog2<8>"])
    assert member["qualifierParts"] == [{
        "name": "StaticLog2",
        "templateArgs": [{"kind": "TemplateArgument", "argKind": "integral",
                          "value": 8}]}]


def test_a_namespace_variable_carries_its_namespace(refs):
    g = ref(refs, "g", ["ns"])
    assert "isLocalVarDeclOrParm" not in g


def test_a_file_scope_variable_is_told_from_a_local_by_the_flag(refs):
    # Neither has a qualifier: the flag is the only difference.
    assert "isLocalVarDeclOrParm" not in ref(refs, "file_g")
    assert ref(refs, "value")["isLocalVarDeclOrParm"] is True


def test_parameters_and_static_locals_are_local(refs):
    assert ref(refs, "p")["isLocalVarDeclOrParm"] is True
    assert ref(refs, "sl")["isLocalVarDeclOrParm"] is True
