#!/usr/bin/env bash
#
# Run the project's own pytest suite against the WebAssembly build.
#
# The suite locates the binary as REPO_ROOT/build/bin/c-to-json, where
# REPO_ROOT is derived from the resolved path of the test file. So rather than
# parameterise fourteen test modules, this assembles a throwaway repo root
# whose build/bin/c-to-json runs the wasm module, and points pytest at that.
# The tests themselves are unmodified, which is the point: passing here means
# the wasm build is answering the same questions the native one is, with the
# same flags and the same fixtures.
#
# tests/ is copied rather than symlinked because the suite calls .resolve() on
# __file__ -- through a symlink it would find the real repo root, and quietly
# test the native binary instead.

set -euo pipefail

# `cd` echoes the directory when it resolved the argument through CDPATH, and
# the substitution below would capture that on top of `pwd`, leaving REPO_ROOT
# holding the path twice. Only bare relative arguments search CDPATH -- which
# is how the Makefile invokes this -- so it hides from `./scripts/...`.
unset CDPATH

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WASM_BIN="${WASM_BIN:-$REPO_ROOT/build-wasm/bin/c-to-json.js}"

if [ ! -f "$WASM_BIN" ]; then
  echo "$0: no wasm build at $WASM_BIN -- run 'make wasm' first" >&2
  exit 1
fi

SHADOW="$(mktemp -d)"
trap 'rm -rf "$SHADOW"' EXIT

cp -r "$REPO_ROOT/tests" "$SHADOW/tests"
ln -s "$REPO_ROOT/dist-include" "$SHADOW/dist-include"
ln -s "$REPO_ROOT/src" "$SHADOW/src"

mkdir -p "$SHADOW/build/bin"
cat > "$SHADOW/build/bin/c-to-json" <<EOF
#!/bin/sh
exec "\${NODE:-node}" "$WASM_BIN" "\$@"
EOF
chmod +x "$SHADOW/build/bin/c-to-json"

echo "running the suite against $WASM_BIN" >&2
cd "$REPO_ROOT"
exec uv run pytest "$SHADOW/tests" "$@"
