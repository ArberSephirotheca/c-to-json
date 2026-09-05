#!/usr/bin/env bash
#
# Cross-compile c-to-json to WebAssembly with Emscripten.
#
# The tool is a LibTooling client, so the whole clang frontend has to exist as
# wasm object code before we can link anything.  Distro packages only ship
# native ELF archives, so the frontend is built from source here.  Four
# stages, each idempotent and separately runnable:
#
#   deps        fetch + unpack the llvm-project source tarball
#   host-tools  native llvm-tblgen / llvm-min-tblgen / clang-tblgen
#   llvm        the clang frontend archives, compiled to wasm
#   ctj         c-to-json itself, linked against those archives
#
# CTJ_WASM_ENV=node (default) produces a drop-in CLI in build-wasm/;
# CTJ_WASM_ENV=web produces an embeddable module in build-wasm-web/.
#
# `all` runs the four in order.  Everything lands under $CTJ_WASM_ROOT
# (default ~/.cache/c-to-json-wasm); nothing is written into the source tree
# except build-wasm/, so the native `make` build is untouched.
#
# Why the tablegens are built natively: the wasm build runs them as part of
# its own build graph (they generate .inc files from .td), and the host CPU
# cannot execute wasm.  Only the tablegens are needed -- building a complete
# native LLVM first, as is sometimes suggested, is an hour of work for three
# binaries.

set -euo pipefail

# A `cd` that resolved its argument through CDPATH prints where it landed, and
# the command substitution below captures that on top of `pwd` -- leaving
# REPO_ROOT holding the path twice, separated by a newline. Only a bare
# relative argument searches CDPATH, which is exactly how the Makefile spells
# these scripts, so the breakage hides from `./scripts/...` and from absolute
# paths and shows up only through `make`.
unset CDPATH

LLVM_VERSION="${LLVM_VERSION:-22.1.8}"
CTJ_WASM_ROOT="${CTJ_WASM_ROOT:-$HOME/.cache/c-to-json-wasm}"
EMSDK="${EMSDK:-$HOME/Work/emsdk}"
JOBS="${JOBS:-$(nproc)}"

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC_DIR="$CTJ_WASM_ROOT/llvm-project-$LLVM_VERSION.src"
HOST_DIR="$CTJ_WASM_ROOT/host-tools"
LLVM_DIR="$CTJ_WASM_ROOT/llvm-wasm"
# node (default) builds a drop-in CLI; web builds a MODULARIZE'd module for
# embedding, and the two need separate cmake caches.
CTJ_WASM_ENV="${CTJ_WASM_ENV:-node}"
if [ "$CTJ_WASM_ENV" = "node" ]; then
  CTJ_DIR="$REPO_ROOT/build-wasm"
else
  CTJ_DIR="$REPO_ROOT/build-wasm-$CTJ_WASM_ENV"
fi
TARBALL="llvm-project-$LLVM_VERSION.src.tar.xz"
TARBALL_URL="https://github.com/llvm/llvm-project/releases/download/llvmorg-$LLVM_VERSION/$TARBALL"

log() { printf '\n=== %s\n' "$*" >&2; }

need() {
  command -v "$1" >/dev/null 2>&1 || {
    echo "$0: required tool '$1' not on PATH" >&2
    exit 1
  }
}

activate_emsdk() {
  [ -f "$EMSDK/emsdk_env.sh" ] || {
    echo "$0: no emsdk at $EMSDK (set EMSDK=...)" >&2
    exit 1
  }
  # emsdk_env.sh is chatty on stderr and trips `set -u`.
  set +u
  # shellcheck disable=SC1091
  source "$EMSDK/emsdk_env.sh" >/dev/null 2>&1
  set -u
  need em++
  need emcmake
}

stage_deps() {
  log "deps: llvm-project $LLVM_VERSION source"
  if [ -d "$SRC_DIR/llvm" ]; then
    echo "already unpacked at $SRC_DIR" >&2
    return
  fi
  mkdir -p "$CTJ_WASM_ROOT/downloads"
  if [ ! -f "$CTJ_WASM_ROOT/downloads/$TARBALL" ]; then
    curl -L --retry 3 -o "$CTJ_WASM_ROOT/downloads/$TARBALL" "$TARBALL_URL"
  fi
  tar -C "$CTJ_WASM_ROOT" -xf "$CTJ_WASM_ROOT/downloads/$TARBALL"
}

stage_host_tools() {
  log "host-tools: native tablegen binaries"
  need cmake
  need ninja
  if [ -x "$HOST_DIR/bin/clang-tblgen" ] &&
     [ -x "$HOST_DIR/bin/llvm-tblgen" ] &&
     [ -x "$HOST_DIR/bin/llvm-min-tblgen" ]; then
    echo "already built in $HOST_DIR/bin" >&2
    return
  fi
  cmake -G Ninja -S "$SRC_DIR/llvm" -B "$HOST_DIR" \
    -DCMAKE_BUILD_TYPE=Release \
    -DLLVM_ENABLE_PROJECTS=clang \
    -DLLVM_TARGETS_TO_BUILD=WebAssembly \
    -DLLVM_ENABLE_ASSERTIONS=OFF \
    -DLLVM_ENABLE_ZLIB=OFF \
    -DLLVM_ENABLE_ZSTD=OFF \
    -DLLVM_ENABLE_TERMINFO=OFF \
    -DLLVM_ENABLE_LIBXML2=OFF \
    -DLLVM_ENABLE_LIBEDIT=OFF \
    -DLLVM_INCLUDE_TESTS=OFF \
    -DLLVM_INCLUDE_BENCHMARKS=OFF \
    -DLLVM_INCLUDE_EXAMPLES=OFF
  ninja -C "$HOST_DIR" -j "$JOBS" llvm-tblgen llvm-min-tblgen clang-tblgen
}

# The wasm frontend build.
#
# LLVM_DEFAULT_TARGET_TRIPLE deserves a note.  It is the triple clang assumes
# for the code it is *parsing*, not the triple it runs on, and this project
# dumps type sizes and record layouts -- so leaving it at the cross-compile
# default (wasm32) would silently change the output: 4-byte long, 4-byte
# pointers, different field offsets.  Pinning it to the native triple keeps a
# wasm c-to-json's JSON identical to the native binary's, which is what makes
# the existing test suite a valid check on this build.
stage_llvm() {
  log "llvm: clang frontend -> wasm"
  activate_emsdk
  if [ ! -f "$LLVM_DIR/build.ninja" ]; then
    emcmake cmake -G Ninja -S "$SRC_DIR/llvm" -B "$LLVM_DIR" \
      -DCMAKE_BUILD_TYPE=Release \
      -DLLVM_ENABLE_PROJECTS=clang \
      -DLLVM_TARGETS_TO_BUILD=WebAssembly \
      -DLLVM_NATIVE_TOOL_DIR="$HOST_DIR/bin" \
      -DLLVM_DEFAULT_TARGET_TRIPLE="${CTJ_WASM_TRIPLE:-x86_64-unknown-linux-gnu}" \
      -DLLVM_HOST_TRIPLE=wasm32-unknown-emscripten \
      -DLLVM_ENABLE_THREADS=OFF \
      -DLLVM_ENABLE_PIC=OFF \
      -DLLVM_ENABLE_ASSERTIONS=OFF \
      -DLLVM_ENABLE_ZLIB=OFF \
      -DLLVM_ENABLE_ZSTD=OFF \
      -DLLVM_ENABLE_TERMINFO=OFF \
      -DLLVM_ENABLE_LIBXML2=OFF \
      -DLLVM_ENABLE_LIBEDIT=OFF \
      -DLLVM_ENABLE_LIBPFM=OFF \
      -DLLVM_ENABLE_BACKTRACES=OFF \
      -DLLVM_ENABLE_CRASH_OVERRIDES=OFF \
      -DLLVM_ENABLE_UNWIND_TABLES=OFF \
      -DLLVM_BUILD_LLVM_DYLIB=OFF \
      -DLLVM_LINK_LLVM_DYLIB=OFF \
      -DLLVM_INCLUDE_TESTS=OFF \
      -DLLVM_INCLUDE_BENCHMARKS=OFF \
      -DLLVM_INCLUDE_EXAMPLES=OFF \
      -DLLVM_BUILD_TOOLS=OFF \
      -DLLVM_BUILD_UTILS=OFF \
      -DCLANG_BUILD_TOOLS=OFF \
      -DCLANG_ENABLE_ARCMT=OFF \
      -DCLANG_ENABLE_STATIC_ANALYZER=OFF
  fi
  # Targeted: `ninja` with no target would also build every backend tool and
  # the clang driver binary, none of which this tool links.  clangTooling
  # pulls its own dependency closure (Driver, Serialization, Rewrite, ...)
  # through the CMake graph, so the list only names what c-to-json calls
  # into directly.  Note the target names have no `lib` prefix -- `ninja
  # libclangTooling` is not a target and fails.
  ninja -C "$LLVM_DIR" -j "$JOBS" \
    clangTooling clangFrontend clangSerialization clangAST clangASTMatchers \
    clangParse clangSema clangAnalysis clangEdit clangLex clangBasic \
    clangDriver clangRewrite clangToolingCore
  # The builtin headers (stddef.h, stdarg.h, ...) live in the resource dir
  # and are a runtime input, not a build product of the archives above.
  ninja -C "$LLVM_DIR" -j "$JOBS" clang-resource-headers
}

stage_ctj() {
  log "ctj: c-to-json -> wasm"
  activate_emsdk
  emcmake cmake -S "$REPO_ROOT" -B "$CTJ_DIR" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCTJ_WASM_LLVM="$LLVM_DIR" \
    -DCTJ_WASM_LLVM_SRC="$SRC_DIR" \
    -DCTJ_WASM_ENV="$CTJ_WASM_ENV"
  cmake --build "$CTJ_DIR" -j "$JOBS"
  log "built ($CTJ_WASM_ENV): $CTJ_DIR/bin/c-to-json.js"
}

usage() {
  # The header comment, minus the shebang: every leading # line, stripped.
  # Matching on the comment rather than a line range keeps this correct when
  # the header is edited.
  awk 'NR > 1 && /^#/ { sub(/^# ?/, ""); print; next } NR > 1 { exit }' \
    "${BASH_SOURCE[0]}"
  echo
  echo "usage: $0 {deps|host-tools|llvm|ctj|all}"
}

case "${1:-all}" in
  deps)       stage_deps ;;
  host-tools) stage_host_tools ;;
  llvm)       stage_llvm ;;
  ctj)        stage_ctj ;;
  all)        stage_deps; stage_host_tools; stage_llvm; stage_ctj ;;
  *)          usage; exit 1 ;;
esac
