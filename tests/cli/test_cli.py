"""Tests for command-line handling: failure must never look like success.

Two failure modes are under regression test here.

``c-to-json`` used to discard the error from ``CommonOptionsParser::create()``
and fall off the end of ``main()``, which implicitly returns 0. A rejected
command line therefore produced exit status 0, an empty stdout and — because
``create()`` reports through an ``llvm::Error`` rather than printing — often
no diagnostic at all. A batch harness reading that as "this file has no
content" would record zeroes for a whole corpus instead of failures.

``cu-to-json`` used to treat the first unrecognised token as the FILENAME, so
``-p=DIR`` became the "filename" and the real source path was pushed into the
clang arguments after ``--``, leaving the tool with nothing to translate. The
wrapper now consumes ``-p`` itself and, because LibTooling lets a
``FixedCompilationDatabase`` built from ``--`` take precedence over ``-p``,
delivers its CUDA flags via ``--extra-arg-before`` so the database survives.
"""
from __future__ import annotations

import json
import os
import shutil
import subprocess
import textwrap
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
C_TO_JSON = REPO_ROOT / "build" / "bin" / "c-to-json"
CU_TO_JSON_SRC = REPO_ROOT / "src" / "cu-to-json"
DIST_INCLUDE = REPO_ROOT / "dist-include"


def _run(args, **kw):
    return subprocess.run(
        [str(a) for a in args], capture_output=True, text=True, **kw
    )


# --------------------------------------------------------------------------
# c-to-json: a rejected command line must fail loudly
# --------------------------------------------------------------------------


@pytest.mark.parametrize(
    "args, label",
    [
        (["--totally-bogus-flag", "x.c"], "unknown option"),
        ([], "no arguments at all"),
        (["-p"], "option missing its value"),
        (["--", "-x", "cuda"], "source path swallowed after --"),
    ],
)
def test_rejected_command_line_exits_nonzero(args, label):
    cp = _run([C_TO_JSON, *args])
    assert cp.returncode != 0, f"{label}: exited 0 (stdout {len(cp.stdout)}B)"
    assert cp.stdout == "", f"{label}: wrote to stdout despite failing"
    assert cp.stderr.strip() != "", f"{label}: failed with no diagnostic"


# --------------------------------------------------------------------------
# cu-to-json: -p must reach c-to-json, and the database must be honoured
# --------------------------------------------------------------------------


@pytest.fixture
def cuda_project(tmp_path):
    """A CUDA source whose include path is only reachable via the database.

    Returns ``(wrapper_path, build_dir)``. The wrapper needs an installed
    layout (``PREFIX/bin`` + ``PREFIX/share/c-to-json/include``), so one is
    assembled in ``tmp_path`` pointing at the in-tree build outputs.
    """
    prefix = tmp_path / "prefix"
    (prefix / "bin").mkdir(parents=True)
    (prefix / "share" / "c-to-json").mkdir(parents=True)
    os.symlink(C_TO_JSON, prefix / "bin" / "c-to-json")
    os.symlink(DIST_INCLUDE, prefix / "share" / "c-to-json" / "include")
    wrapper = prefix / "bin" / "cu-to-json"
    shutil.copy(CU_TO_JSON_SRC, wrapper)

    proj = tmp_path / "proj"
    (proj / "inc").mkdir(parents=True)
    (proj / "inc" / "helper.h").write_text("#define SCALE 256\n")
    (proj / "need_inc.cu").write_text(
        textwrap.dedent(
            """\
            #include "helper.h"
            __global__ void k(int *out) { out[threadIdx.x] = SCALE; }
            """
        )
    )
    # Deliberately minimal: -x cuda and the -I, with no CUDA stub flags. Those
    # are the wrapper's job to contribute on top.
    (proj / "compile_commands.json").write_text(
        json.dumps(
            [
                {
                    "directory": str(proj),
                    "command": f"clang++ -x cuda -I{proj / 'inc'} -c need_inc.cu",
                    "file": str(proj / "need_inc.cu"),
                }
            ]
        )
    )
    return wrapper, proj


def _kernel_body(stdout: str) -> str:
    """JSON text of the ``k`` kernel's subtree."""
    doc = json.loads(stdout)

    def walk(n):
        if isinstance(n, dict):
            yield n
            for v in n.values():
                yield from walk(v)
        elif isinstance(n, list):
            for v in n:
                yield from walk(v)

    found = [
        n for n in walk(doc)
        if n.get("kind") == "FunctionDecl" and n.get("name") == "k"
    ]
    assert found, "kernel k missing from output"
    return json.dumps(found[0])


@pytest.mark.parametrize(
    "spelling",
    [
        pytest.param(lambda d: [f"-p={d}", "need_inc.cu"], id="joined"),
        pytest.param(lambda d: ["-p", str(d), "need_inc.cu"], id="two-arg"),
        pytest.param(lambda d: ["need_inc.cu", "-p", str(d)], id="trailing"),
    ],
)
def test_build_path_is_honoured(cuda_project, spelling):
    """Every ``-p`` spelling compiles, and picks up the database's own -I.

    ``SCALE`` is only defined in ``inc/helper.h``, which is reachable solely
    through the ``-I`` recorded in ``compile_commands.json``. Finding 256 in
    the kernel body proves the database entry was used rather than discarded.
    """
    wrapper, proj = cuda_project
    cp = _run([wrapper, *spelling(proj)], cwd=proj)
    assert cp.returncode == 0, cp.stderr[:400]
    assert '"value": "256"' in _kernel_body(cp.stdout), (
        "database's -I was not applied: SCALE did not expand"
    )


def test_without_build_path_the_include_is_not_found(cuda_project):
    """Baseline: absent ``-p``, nothing supplies ``inc/``, so it must fail.

    This is what keeps the test above honest — it shows 256 arrives because of
    the database and not from some other flag the wrapper happens to add.
    """
    wrapper, proj = cuda_project
    cp = _run([wrapper, "need_inc.cu"], cwd=proj)
    assert cp.returncode != 0
    assert "helper.h" in cp.stderr


def test_explicit_include_still_works(cuda_project):
    """The pre-existing ``FILENAME -Iinc`` form is unaffected."""
    wrapper, proj = cuda_project
    cp = _run([wrapper, "need_inc.cu", "-Iinc"], cwd=proj)
    assert cp.returncode == 0, cp.stderr[:400]
    assert '"value": "256"' in _kernel_body(cp.stdout)


def test_option_is_not_mistaken_for_the_filename(cuda_project):
    """An unrecognised option must be reported, not used as the source path."""
    wrapper, proj = cuda_project
    cp = _run([wrapper, "--bogus-opt", "need_inc.cu"], cwd=proj)
    assert cp.returncode != 0
    assert cp.stdout == ""
    assert "FILENAME" in cp.stderr


def test_missing_option_value_is_reported(cuda_project):
    wrapper, proj = cuda_project
    cp = _run([wrapper, "need_inc.cu", "-p"], cwd=proj)
    assert cp.returncode != 0
    assert "expects a value" in cp.stderr


def test_clang_flags_starting_with_p_are_not_captured(cuda_project):
    """``-pipe`` is a clang flag and must not be parsed as ``-p`` + value."""
    wrapper, proj = cuda_project
    cp = _run([wrapper, "need_inc.cu", "-Iinc", "-pipe"], cwd=proj)
    assert cp.returncode == 0, cp.stderr[:400]
