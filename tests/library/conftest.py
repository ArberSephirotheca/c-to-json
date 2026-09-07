"""Pytest configuration: skip the suite when the web build isn't there."""
from __future__ import annotations

import os
import shutil
from pathlib import Path

import pytest

from _library_helpers import NODE, WEB_MODULE

HERE = Path(__file__).parent


def pytest_collection_modifyitems(config, items):
    """Skip this directory's tests, and only this directory's.

    ``items`` is the whole session's collection, not this conftest's subtree,
    so the filter is load-bearing: without it a missing web build skips the
    native suite too, and reports the reason as "no web build" for tests that
    never wanted one. The sibling conftests get away with the same shape only
    because their condition is almost always false.
    """
    if not WEB_MODULE.exists():
        reason = (f"{WEB_MODULE} not built; run "
                  f"`CTJ_WASM_ENV=web scripts/build-wasm.sh ctj` first")
    elif shutil.which(NODE) is None:
        reason = f"no node interpreter ({NODE}) on PATH"
    else:
        return
    skip = pytest.mark.skip(reason=reason)
    prefix = str(HERE) + os.sep
    for item in items:
        if str(getattr(item, "path", None) or item.fspath).startswith(prefix):
            item.add_marker(skip)
