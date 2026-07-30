"""Pytest configuration: skip the suite when the binary isn't built."""
from __future__ import annotations

from pathlib import Path

import pytest

C_TO_JSON = Path(__file__).resolve().parents[2] / "build" / "bin" / "c-to-json"


def pytest_collection_modifyitems(config, items):
    if C_TO_JSON.exists():
        return
    skip = pytest.mark.skip(reason=f"{C_TO_JSON} not built; run `make` first")
    for item in items:
        item.add_marker(skip)
