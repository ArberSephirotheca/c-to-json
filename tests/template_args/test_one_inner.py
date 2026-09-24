"""A template argument's contents are written once, by whoever owns them.

An expression or pack template argument has contents, and two things could
write them: the node dumper, and the traverser walking into the same thing.
Both did. Every such node carried ``inner`` twice -- an object holding just
the top node, then an array holding its whole subtree.

JSON text keeps both, and readers disagreed about which one they got. A parser
building an assoc list answers a lookup with the first; a parser building a
map keeps the last. So the same dump said ``inner`` was an object to one
consumer and an array to another, and moving a consumer from one parser to the
other silently changed the shape of that field.

The node dumper now writes contents only where nothing else will -- a
structured ``templateArgs`` list, a parameter's ``defaultArg``, an
``explicitTemplateArgs`` list -- which is what ``writeTemplateArgument``
marks. Where the traverser is driving, the array is the only copy.

The two forms are not interchangeable, which is why the test asserts each one
where it belongs: the traverser's array holds the argument's whole subtree,
the object holds the argument's top node and no children.
"""
from __future__ import annotations

import collections
import json
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURE = Path(__file__).parent / "fixtures" / "one_inner.cpp"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"


@pytest.fixture(scope="module")
def dump():
    """The fixture's dump, parsed twice: as a tree, and as raw key lists.

    json.loads collapses a repeated key, which is the very thing under test,
    so the duplicate check reads the pairs before they collapse.
    """
    cp = subprocess.run(
        [str(C_TO_JSON), str(FIXTURE), "--", "-std=c++17"],
        capture_output=True, text=True,
    )
    assert cp.returncode == 0, cp.stderr
    repeated = collections.Counter()

    def hook(pairs):
        for key, n in collections.Counter(k for k, _ in pairs).items():
            if n > 1:
                repeated[key] += 1
        return dict(pairs)

    return json.loads(cp.stdout, object_pairs_hook=hook), repeated


def walk(node, parent=None):
    if isinstance(node, dict):
        yield node, parent
        for value in node.values():
            yield from walk(value, node)
    elif isinstance(node, list):
        for value in node:
            yield from walk(value, parent)


def arguments(doc, parent_kind, arg_kind):
    """Arguments under a node the traverser emitted.

    A structured type object carries ``qualType`` and its own ``templateArgs``
    list, which the node dumper writes; a node the traverser walked into does
    not. Only the second is the shape under test here.
    """
    return [n for n, p in walk(doc)
            if n.get("kind") == "TemplateArgument"
            and n.get("argKind") == arg_kind
            and (p or {}).get("kind") == parent_kind
            and "qualType" not in (p or {})]


def test_no_node_carries_the_same_key_twice(dump):
    _, repeated = dump
    assert dict(repeated) == {}


def test_a_traverser_driven_expression_argument_has_one_array(dump):
    """``Box<N + 1>`` as a type: the traverser walks the expression, so the
    array is the only copy, and it carries the whole ``N + 1``."""
    doc, _ = dump
    args = arguments(doc, "TemplateSpecializationType", "expression")
    assert len(args) == 1, "fixture no longer produces the shape under test"
    inner = args[0]["inner"]
    assert isinstance(inner, list) and len(inner) == 1
    assert inner[0]["kind"] == "BinaryOperator"
    assert [c["kind"] for c in inner[0]["inner"]] == \
           ["DeclRefExpr", "IntegerLiteral"]


def test_a_traverser_driven_pack_argument_has_one_array(dump):
    """``Pack<int, float>``: the elements arrive once, as the array."""
    doc, _ = dump
    args = arguments(doc, "ClassTemplateSpecializationDecl", "pack")
    assert args, "fixture no longer produces the shape under test"
    for arg in args:
        inner = arg["inner"]
        assert isinstance(inner, list)
        assert [e["argKind"] for e in inner] == ["type", "type"]
        assert [e["type"] for e in inner] == ["int", "float"]


def test_a_default_argument_still_carries_its_expression(dump):
    """The other half of the fix, and the easy thing to break with it.

    Nothing walks a parameter's ``defaultArg``, so suppressing the node
    dumper's copy everywhere would have left ``2 + 3`` with nothing under it.
    """
    doc, _ = dump
    params = [n for n, _ in walk(doc)
              if n.get("kind") == "NonTypeTemplateParmDecl" and "defaultArg" in n]
    assert len(params) == 1
    arg = params[0]["defaultArg"]
    assert arg["argKind"] == "expression"
    assert arg["inner"]["kind"] == "BinaryOperator"
    assert arg["inner"]["opcode"] == "+"
