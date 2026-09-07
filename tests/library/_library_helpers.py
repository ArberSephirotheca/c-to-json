"""Where the web build and its interpreter are, for this suite.

Separate from conftest.py because both the conftest and the tests need these,
and importing a conftest by name is ambiguous once a repository has several.
Named for its suite rather than `_helpers` for the same reason: the test
directories have no `__init__.py`, so each one is put on `sys.path` and two
files with the same basename resolve to whichever pytest imported first --
`tests/launch/_helpers.py` already holds that name.
"""
from __future__ import annotations

import os
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
DRIVER = Path(__file__).parent / "driver.cjs"

# The entry point is only linked into the web build -- the node build is a CLI
# and reaches the same code through main().
WEB_MODULE = Path(
    os.environ.get(
        "CTJ_WEB_MODULE", REPO_ROOT / "build-wasm-web" / "bin" / "c-to-json.js"
    )
)

# $NODE picks the interpreter, and it is worth setting: the module is 30MB and
# a run is dominated by how fast the host's V8 compiles it.
NODE = os.environ.get("NODE", "node")
