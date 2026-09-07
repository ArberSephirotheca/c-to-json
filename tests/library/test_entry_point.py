"""Tests for the library entry point of the web build (src/Library.h).

The CLI answers a question by being a process: paths in, exit status out,
stdout redirected. A page has none of that, so the same tool is also reachable
as ``Module.ctjRun(request)`` -- source text in, bytes and structured
diagnostics out. What follows is that contract.

Two of these are regressions rather than features.

``-sEXIT_RUNTIME=1`` tore the runtime down when the first call finished, so a
second ``callMain`` threw ``null function or function signature mismatch`` and
a page analysing a second kernel crashed. The web build now links with 0.

``cu-to-json`` is a bash script, and a browser has no bash, so its nine CUDA
flags used to be transcribed by hand into every wasm caller. ``cuda: true``
is where they live now, and ``test_cuda_defaults_match_the_wrapper`` reads the
wrapper's own array and checks the two still produce the same bytes.

``format: "events"`` is the same walk handed to a third backend, which writes
a flat tag stream (``src/EventBackend.h``) that ``Module.ctjDecodeEvents``
turns into an object graph in one pass -- cheaper than formatting text and
parsing it back. What makes it a backend rather than a second dumper is that
the decoded graph is exactly what the JSON path parses to, which is asserted
here.
"""
from __future__ import annotations

import json
import re
import shlex
import subprocess

import pytest

from _library_helpers import DRIVER, NODE, REPO_ROOT, WEB_MODULE

SAXPY = """__global__ void saxpy(int n, float a, float *x, float *y) {
  int i = blockIdx.x * blockDim.x + threadIdx.x;
  if (i < n) y[i] = a * x[i] + y[i];
}
"""
HELPER_H = "__device__ int helper(int i);\n"
HELPER_CU = "__device__ int helper(int i) { return i + 1; }\n"
CALLER_CU = """#include "helper.h"
__global__ void k(int *out) { out[threadIdx.x] = helper(threadIdx.x); }
"""

# Where the web build preloads dist-include into MEMFS, which is also where a
# native install under /usr would put it.
WASM_PREFIX = "/usr"


def wrapper_cuda_flags(prefix: str) -> list[str]:
    """The CUDA flags ``cu-to-json`` passes, read out of the script itself.

    Read rather than copied on purpose: this is the only thing standing
    between the shell's list and the one ``Request::Cuda`` holds in
    src/Library.cpp, which no compiler or linker relates to each other.
    """
    text = (REPO_ROOT / "src" / "cu-to-json").read_text()
    body = re.search(r"^cuda_flags=\(\n(.*?)^\)$", text, re.S | re.M)
    assert body, "cu-to-json no longer spells its flags as `cuda_flags=(...)`"
    return [tok.replace("$PREFIX", prefix) for tok in shlex.split(body.group(1))]


@pytest.fixture(scope="module")
def results():
    """Every step below, run against one instance of the module.

    Instantiating it costs about a second, and the point of the entry point is
    that a module serves call after call -- so the suite shares one, which
    also makes the repeat-call assertions mean something.
    """
    cuda = wrapper_cuda_flags(WASM_PREFIX)
    steps = [
        {"op": "write", "path": "/helper.h", "text": HELPER_H},
        {"op": "write", "path": "/saxpy.cu", "text": SAXPY},
        # Three calls in a row, the first and third asking for the same thing.
        {"op": "ctjRun", "name": "id", "names": ["saxpy"],
         "request": {"sources": [{"path": "saxpy.cu", "text": SAXPY}],
                     "cuda": True, "printId": True}},
        {"op": "ctjRun", "name": "noid", "names": ["saxpy"],
         "request": {"sources": [{"path": "/saxpy.cu", "text": SAXPY}],
                     "cuda": True}},
        {"op": "ctjRun", "name": "id_again", "names": ["saxpy"],
         "request": {"sources": [{"path": "saxpy.cu", "text": SAXPY}],
                     "cuda": True, "printId": True}},
        # The same work through the older path, twice.
        {"op": "callMain", "name": "cli", "out": "/cli.json", "names": ["saxpy"],
         "args": ["-o", "/cli.json", "/saxpy.cu", "--", *cuda]},
        {"op": "callMain", "name": "cli_again", "out": "/cli2.json",
         "names": ["saxpy"],
         "args": ["-o", "/cli2.json", "/saxpy.cu", "--", *cuda]},
        {"op": "ctjRun", "name": "broken",
         "request": {"sources": [{"path": "bad.cu", "text": "int x = ;\n"}],
                     "cuda": True}},
        {"op": "ctjRun", "name": "empty", "request": {"sources": []}},
        {"op": "ctjRun", "name": "multi", "names": ["k", "helper"],
         "request": {"sources": [{"path": "caller.cu", "text": CALLER_CU},
                                 {"path": "helper.cu", "text": HELPER_CU}],
                     "cuda": True, "printId": True, "includes": ["/"]}},
        {"op": "ctjRun", "name": "macro", "names": ["k"],
         "request": {"sources": [{"path": "m.cu",
                                  "text": "__global__ void k(int *o) { o[0] = WIDTH; }\n"}],
                     "cuda": True, "macros": ["WIDTH=42"]}},
        # The event backend, against the JSON path it has to agree with.
        # No printId: ids are node addresses and differ per call.
        {"op": "ctjRunGraph", "name": "graph", "names": ["saxpy"],
         "compareWithJson": True,
         "request": {"sources": [{"path": "/saxpy.cu", "text": SAXPY}],
                     "cuda": True}},
        {"op": "ctjRunGraph", "name": "graph_again", "names": ["saxpy"],
         "request": {"sources": [{"path": "/saxpy.cu", "text": SAXPY}],
                     "cuda": True, "printId": True}},
        {"op": "ctjRunGraph", "name": "graph_broken",
         "request": {"sources": [{"path": "bad.cu", "text": "int x = ;\n"}],
                     "cuda": True}},
        {"op": "ctjRunGraph", "name": "graph_empty", "request": {"sources": []}},
        # The stream itself, so a size regression is visible and the header
        # is asserted to be what src/EventBackend.h documents.
        {"op": "ctjRun", "name": "events",
         "request": {"sources": [{"path": "/saxpy.cu", "text": SAXPY}],
                     "cuda": True, "format": "events"}},
        {"op": "ctjRun", "name": "cbor",
         "request": {"sources": [{"path": "saxpy.cu", "text": SAXPY}],
                     "cuda": True, "cbor": True}},
        # No -x cuda, so __global__ is not a keyword: the switch is doing the
        # work, not the file extension.
        {"op": "ctjRun", "name": "nocuda",
         "request": {"sources": [{"path": "saxpy.cu", "text": SAXPY}]}},
    ]
    cp = subprocess.run(
        [NODE, str(DRIVER), str(WEB_MODULE)],
        input=json.dumps(steps), capture_output=True, text=True,
    )
    assert cp.returncode == 0, f"driver failed:\n{cp.stderr}"
    out = json.loads(cp.stdout)
    return {r["name"]: r for r in out["results"]}, out["stderr"]


@pytest.fixture(scope="module")
def steps(results):
    return results[0]


def test_a_call_returns_the_dump(steps):
    r = steps["id"]
    assert r["status"] == 0, r.get("diagnostics")
    assert r["found"] == {"saxpy": 1}
    assert r["head"].startswith("7b")  # '{'


def test_the_module_serves_call_after_call(steps):
    """The regression: with EXIT_RUNTIME=1 the second call threw."""
    for name in ("id", "noid", "id_again", "cli", "cli_again"):
        assert "threw" not in steps[name], f"{name}: {steps[name].get('threw')}"
    assert steps["cli"]["sha"] == steps["cli_again"]["sha"]
    assert steps["id_again"]["found"] == steps["id"]["found"]


def test_cuda_defaults_match_the_wrapper(steps):
    """``cuda: true`` and the flags cu-to-json passes produce the same bytes.

    Without ``printId`` the dump is deterministic -- the ids are node
    addresses and nothing else varies between runs -- so this is an equality,
    not a resemblance.
    """
    assert steps["noid"]["status"] == 0
    assert steps["cli"]["status"] == 0
    assert steps["noid"]["sha"] == steps["cli"]["sha"]


def test_the_cuda_switch_is_what_makes_it_cuda(steps):
    """Same source, same virtual path, no ``cuda`` -- and it fails to parse."""
    assert steps["nocuda"]["status"] != 0
    assert any(d["level"] == "error" for d in steps["nocuda"]["diagnostics"])


def test_a_broken_source_comes_back_as_a_diagnostic(steps):
    r = steps["broken"]
    assert r["status"] != 0
    errors = [d for d in r["diagnostics"] if d["level"] == "error"]
    assert errors, r["diagnostics"]
    assert errors[0]["file"] == "/bad.cu"
    assert errors[0]["line"] == 1
    assert errors[0]["column"] > 0
    assert errors[0]["message"].strip()


def test_diagnostics_do_not_also_go_to_the_console(results):
    """A library caller reads them from the response, not from a stream it
    would have to scrape."""
    _, console = results
    assert console == []


def test_a_request_with_no_source_fails_without_parsing(steps):
    r = steps["empty"]
    assert r["status"] != 0
    assert r["size"] == 0
    assert [d["message"] for d in r["diagnostics"]] == ["no source given"]


def test_several_sources_make_one_program(steps):
    """faial's ``extra_files``: a call in one file, its definition in
    another, and one dump covering both."""
    r = steps["multi"]
    assert r["status"] == 0, r["diagnostics"]
    assert r["found"]["k"] == 1
    assert r["found"]["helper"] >= 2  # the declaration and the definition


def test_macros_reach_the_source(steps):
    r = steps["macro"]
    assert r["status"] == 0, r["diagnostics"]
    assert r["found"] == {"k": 1}


def test_cbor_comes_back_as_cbor(steps):
    r = steps["cbor"]
    assert r["status"] == 0, r["diagnostics"]
    assert not r["head"].startswith("7b"), "still JSON"
    assert r["sha"] != steps["noid"]["sha"]


# --------------------------------------------------------------------------
# The event backend
# --------------------------------------------------------------------------


def test_the_event_stream_says_what_it_is(steps):
    """A tagged container, not a bare blob: "CTJE" then version 1."""
    r = steps["events"]
    assert r["status"] == 0, r.get("diagnostics")
    assert bytes.fromhex(r["head"]) == b"CTJE"
    assert 0 < r["size"] < steps["noid"]["size"], "no smaller than the JSON"


def test_the_graph_is_what_the_bytes_parse_to(steps):
    """The whole claim of the event backend, as an equality.

    Same walk, same options, one formatted as text and parsed and one decoded
    from the stream: deep-equal, or the backend is emitting a different dump.
    """
    r = steps["graph"]
    assert "threw" not in r, r.get("threw")
    assert r["status"] == 0, r["diagnostics"]
    assert r["equalsJson"] is True, r.get("difference")
    assert r["rootKind"] == "TranslationUnitDecl"
    assert r["found"] == {"saxpy": 1}


def test_the_event_backend_serves_call_after_call(steps):
    r = steps["graph_again"]
    assert "threw" not in r, r.get("threw")
    assert r["status"] == 0, r["diagnostics"]
    assert r["found"] == {"saxpy": 1}
    assert r["decls"] == steps["graph"]["decls"]


def test_the_event_backend_reports_errors_the_same_way(steps):
    r = steps["graph_broken"]
    assert r["status"] != 0
    errors = [d for d in r["diagnostics"] if d["level"] == "error"]
    assert errors, r["diagnostics"]
    assert errors[0]["file"] == "/bad.cu"
    assert errors[0]["line"] == 1


def test_the_event_backend_hands_back_nothing_when_asked_for_nothing(steps):
    """A failed request has no graph at all rather than an empty object."""
    r = steps["graph_empty"]
    assert r["status"] != 0
    assert r["hasValue"] is False
    assert [d["message"] for d in r["diagnostics"]] == ["no source given"]
