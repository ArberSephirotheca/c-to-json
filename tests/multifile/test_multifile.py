"""One invocation, several sources, one program.

A kernel whose callee is defined in a sibling .cu used to be undumpable in a
useful form: the callee was a body-less declaration, and a consumer that needs
the body had to discard the caller. Passing every source to a single
invocation emits one ``TranslationUnitDecl`` whose ``inner[]`` is each unit's
top-level declarations concatenated in input order, so the definition is
there to be found.

Nothing is merged. A declaration reached through a shared header appears once
per unit that includes it, and a call site's ``referencedDecl`` still points
at the declaration its own unit saw.

The property under test that is not merely cosmetic is ``id`` uniqueness. Ids
are node addresses and a consumer ties a call site to a declaration by id, so
two units that reused an address would resolve a call to the wrong
declaration — silently, since nothing about the output would look wrong. That
is why every source is parsed by one process with every AST held alive, and
why ``test_ids_are_unique_across_inputs`` exists.
"""
from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURES = Path(__file__).parent / "fixtures"
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"
CU_TO_JSON_SRC = REPO_ROOT / "src" / "cu-to-json"
DIST_INCLUDE = REPO_ROOT / "dist-include"

CUDA_FLAGS = [
    "-x", "cuda",
    "-nocudainc",
    "-nocudalib",
    "-I", str(DIST_INCLUDE),
    "-include", str(DIST_INCLUDE / "cuda.h"),
]

POINTER = re.compile(r"^0x[0-9a-f]+$")


def run_c_to_json(*sources: str, flags: list[str] | None = None) -> dict:
    """Dump ``fixtures/<source>...`` in one invocation and parse the JSON."""
    args = [str(C_TO_JSON), *(flags or [])]
    args += [str(FIXTURES / s) for s in sources]
    args += ["--", *CUDA_FLAGS]
    cp = subprocess.run(args, capture_output=True, text=True, check=True)
    return json.loads(cp.stdout)


def strip_pointers(node):
    """Replace every hex-pointer string with a constant.

    Ids are addresses, so they differ between processes; everything else about
    a unit's dump is reproducible. Erasing them is what lets a merged run be
    compared against the single-source runs it is supposed to concatenate.
    """
    if isinstance(node, dict):
        return {k: strip_pointers(v) for k, v in node.items()}
    if isinstance(node, list):
        return [strip_pointers(v) for v in node]
    if isinstance(node, str) and POINTER.match(node):
        return "0xPTR"
    return node


def walk(node):
    """Yield every dict in the document."""
    if isinstance(node, dict):
        yield node
        for v in node.values():
            yield from walk(v)
    elif isinstance(node, list):
        for v in node:
            yield from walk(v)


def node_ids(node) -> set[str]:
    """Ids of nodes proper, excluding bare decl refs.

    A bare decl ref (``referencedDecl`` and friends) repeats the id of the
    declaration it points at, which is the whole point of it; only nodes
    carrying a ``range`` are real AST nodes with an identity of their own.
    """
    return {
        n["id"] for n in walk(node)
        if "range" in n and isinstance(n.get("id"), str)
    }


def top_level(doc) -> list[dict]:
    return doc["inner"]


def functions(doc, name: str) -> list[dict]:
    return [
        n for n in top_level(doc)
        if n.get("kind") == "FunctionDecl" and n.get("name") == name
    ]


def has_body(fn: dict) -> bool:
    return any(c.get("kind") == "CompoundStmt" for c in fn.get("inner", []))


@pytest.fixture(scope="module")
def dumps():
    """``(merged, solo_main, solo_worker)`` — one dump each, ids included."""
    return (
        run_c_to_json("main.cu", "worker.cu", flags=["-print-id"]),
        run_c_to_json("main.cu", flags=["-print-id"]),
        run_c_to_json("worker.cu", flags=["-print-id"]),
    )


# --------------------------------------------------------------------------
# Shape: one program, declarations concatenated in input order
# --------------------------------------------------------------------------


def test_root_is_a_single_translation_unit(dumps):
    merged, _, _ = dumps
    assert merged["kind"] == "TranslationUnitDecl"


def test_declarations_are_the_inputs_concatenated_in_order(dumps):
    """The merged inner[] is solo-main's followed by solo-worker's, verbatim.

    Compared with pointers erased, so this pins the whole subtree of every
    declaration — not just its name — and pins the order too.
    """
    merged, solo_main, solo_worker = dumps
    expected = strip_pointers(top_level(solo_main)) + strip_pointers(
        top_level(solo_worker)
    )
    assert strip_pointers(top_level(merged)) == expected


def test_duplicate_declarations_from_a_shared_header_are_kept(dumps):
    """Both units include kernels.cuh, so both prototypes appear twice."""
    merged, _, _ = dumps
    scales = functions(merged, "scale")
    assert len(scales) == 3, "expected two prototypes and one definition"
    assert [has_body(f) for f in scales] == [False, False, True]


# --------------------------------------------------------------------------
# The point of the feature: a call reaches a definition in another file
# --------------------------------------------------------------------------


def test_callee_body_is_absent_from_the_launching_file_alone(dumps):
    """Baseline. Without worker.cu there is no body for the kernel."""
    _, solo_main, _ = dumps
    assert functions(solo_main, "scale"), "prototype missing"
    assert not any(has_body(f) for f in functions(solo_main, "scale"))


def test_callee_body_arrives_with_the_sibling_source(dumps):
    merged, _, _ = dumps
    bodies = [f for f in functions(merged, "scale") if has_body(f)]
    assert len(bodies) == 1
    device_fns = [f for f in functions(merged, "helper") if has_body(f)]
    assert len(device_fns) == 1, "__device__ helper defined in its own .cu"


def test_launch_site_survives_and_names_its_kernel():
    """The launch in main.cu is still analysed, with the callee now dumped."""
    merged = run_c_to_json(
        "main.cu", "worker.cu", flags=["-print-id", "-launch-params"]
    )
    launches = [n for n in top_level(merged) if n.get("kind") == "LaunchParam"]
    assert len(launches) == 1
    assert launches[0]["kernel"]["name"] == "scale"


# --------------------------------------------------------------------------
# The hard requirement: ids are unique across the whole output
# --------------------------------------------------------------------------


def test_ids_are_unique_across_inputs(dumps):
    """No address is handed out twice across the two units.

    The boundary between the units is the length of the solo main.cu dump —
    asserted first, since the split is only meaningful if the merged output
    really is the two dumps back to back.
    """
    merged, solo_main, solo_worker = dumps
    top = top_level(merged)
    boundary = len(top_level(solo_main))
    assert boundary + len(top_level(solo_worker)) == len(top)

    first, second = node_ids(top[:boundary]), node_ids(top[boundary:])
    assert first and second, "expected ids on both sides of the boundary"
    assert not (first & second), (
        f"{len(first & second)} ids shared between the two inputs"
    )


def test_the_two_units_are_not_the_same_nodes(dumps):
    """Sanity check on the test above: the units are separately allocated.

    If both halves were somehow the same AST, the uniqueness assertion would
    pass vacuously for the wrong reason. The shared header's prototypes must
    be distinct objects.
    """
    merged, _, _ = dumps
    ids = [f["id"] for f in functions(merged, "scale")]
    assert len(set(ids)) == len(ids)


# --------------------------------------------------------------------------
# stderr carries diagnostics and nothing else
# --------------------------------------------------------------------------


def test_several_sources_print_nothing_to_stderr():
    """No progress chatter, however many sources are given.

    ``ClangTool::run`` announces ``[N/M] Processing file ...`` whenever it
    holds more than one path, and faial-drf wants stderr to carry
    diagnostics only. Each source gets its own tool so the line never fires.
    """
    cp = subprocess.run(
        [str(C_TO_JSON), str(FIXTURES / "main.cu"), str(FIXTURES / "worker.cu"),
         "--", *CUDA_FLAGS],
        capture_output=True, text=True,
    )
    assert cp.returncode == 0, cp.stderr[:400]
    assert cp.stderr == "", f"stderr not empty: {cp.stderr[:300]!r}"


def test_diagnostics_still_reach_stderr(tmp_path):
    """The counterpart: silencing progress must not silence errors.

    Keeps the test above honest — muting stderr wholesale would pass it.
    """
    broken = tmp_path / "broken.cu"
    broken.write_text("__global__ void k(int *p) { p[0] = no_such_name; }\n")
    cp = subprocess.run(
        [str(C_TO_JSON), str(FIXTURES / "worker.cu"), str(broken),
         "--", *CUDA_FLAGS],
        capture_output=True, text=True,
    )
    assert cp.returncode != 0, "a source that failed to compile exited 0"
    assert "error:" in cp.stderr


# --------------------------------------------------------------------------
# cu-to-json: the wrapper takes several sources
# --------------------------------------------------------------------------


@pytest.fixture
def wrapper(tmp_path):
    """``cu-to-json`` in an installed layout over the in-tree build."""
    prefix = tmp_path / "prefix"
    (prefix / "bin").mkdir(parents=True)
    (prefix / "share" / "c-to-json").mkdir(parents=True)
    os.symlink(C_TO_JSON, prefix / "bin" / "c-to-json")
    os.symlink(DIST_INCLUDE, prefix / "share" / "c-to-json" / "include")
    path = prefix / "bin" / "cu-to-json"
    shutil.copy(CU_TO_JSON_SRC, path)
    return path


def test_wrapper_accepts_several_sources(wrapper):
    cp = subprocess.run(
        [str(wrapper), str(FIXTURES / "main.cu"), str(FIXTURES / "worker.cu")],
        capture_output=True, text=True,
    )
    assert cp.returncode == 0, cp.stderr[:400]
    doc = json.loads(cp.stdout)
    assert doc["kind"] == "TranslationUnitDecl"
    assert any(has_body(f) for f in functions(doc, "scale"))


def test_wrapper_still_forwards_flags_after_the_sources(wrapper, tmp_path):
    """Sources are the leading run; the first flag ends them.

    ``-D`` here has to reach clang, and both sources have to reach c-to-json.
    """
    (tmp_path / "extra.cu").write_text(
        "__global__ void other(int *p) { p[0] = LIMIT; }\n"
    )
    cp = subprocess.run(
        [
            str(wrapper),
            str(FIXTURES / "worker.cu"),
            str(tmp_path / "extra.cu"),
            "-DLIMIT=7",
        ],
        capture_output=True, text=True,
    )
    assert cp.returncode == 0, cp.stderr[:400]
    doc = json.loads(cp.stdout)
    assert functions(doc, "other"), "second source was dropped"
    assert any(
        n.get("value") == "7"
        for n in walk(functions(doc, "other")[0])
        if n.get("kind") == "IntegerLiteral"
    ), "-D did not reach clang"


def test_wrapper_rejects_a_leading_option(wrapper):
    """Unchanged: an option in the source slot is an error, not a filename."""
    cp = subprocess.run(
        [str(wrapper), "--bogus-opt", str(FIXTURES / "worker.cu")],
        capture_output=True, text=True,
    )
    assert cp.returncode != 0
    assert cp.stdout == ""
    assert "FILENAME" in cp.stderr


def test_wrapper_build_path_covers_every_source(wrapper, tmp_path):
    """With ``-p``, each source picks up its own compile_commands.json entry.

    ``one.cu`` needs ``inc_one/``, ``two.cu`` needs ``inc_two/``; neither
    include path is on the other's command line, so both files compiling
    proves each got its own entry rather than the first one's.
    """
    proj = tmp_path / "proj"
    for n, macro in (("one", "ONE 1"), ("two", "TWO 2")):
        (proj / f"inc_{n}").mkdir(parents=True)
        (proj / f"inc_{n}" / f"{n}.h").write_text(f"#define {macro}\n")
    (proj / "one.cu").write_text(
        '#include "one.h"\n__global__ void k1(int *p) { p[0] = ONE; }\n'
    )
    (proj / "two.cu").write_text(
        '#include "two.h"\n__global__ void k2(int *p) { p[0] = TWO; }\n'
    )
    (proj / "compile_commands.json").write_text(
        json.dumps([
            {
                "directory": str(proj),
                "command": f"clang++ -x cuda -I{proj / f'inc_{n}'} -c {n}.cu",
                "file": str(proj / f"{n}.cu"),
            }
            for n in ("one", "two")
        ])
    )

    cp = subprocess.run(
        [str(wrapper), "one.cu", "two.cu", "-p", str(proj)],
        cwd=proj, capture_output=True, text=True,
    )
    assert cp.returncode == 0, cp.stderr[:400]
    doc = json.loads(cp.stdout)
    assert functions(doc, "k1") and functions(doc, "k2")
