# C-AST serialization to JSON

This tool serializes the AST of a C file as a JSON object.

### [Download `c-to-json-bin.tar.bz2` for Linux x86-64bits](https://gitlab.com/umb-svl/c-to-json/-/jobs/artifacts/main/raw/build/c-to-json-bin.tar.bz2?job=build-linux)
### [Download `c-to-json-bin.tar.bz2` for macOS arm64 (M1/M2/M3)](https://gitlab.com/umb-svl/c-to-json/-/jobs/artifacts/main/raw/build/c-to-json-bin.tar.bz2?job=build-mac)
### [Download `c-to-json_1.0.0_amd64.deb` for Debian/Ubuntu/PopOS! x86-64bits](https://gitlab.com/umb-svl/c-to-json/-/jobs/artifacts/main/raw/build/c-to-json_1.0.0_amd64.deb?job=build)

Docker scripts for:
- [llvm-15.0 in Ubuntu 22.04](docker/llvm-15.Dockerfile)
- [llvm-16.0 in Ubuntu 24.04](docker/llvm-16.Dockerfile)
- [llvm-17.0 in Ubuntu 24.04](docker/llvm-17.Dockerfile)
- [llvm-18.0 in Ubuntu 24.04](docker/llvm-18.Dockerfile)

# Build from source

```bash
$ make       # compiles c-to-json
$ make bdist # generates the binary distribution
$ ls build/c-to-json-bin.tar.bz2 # should generate a c-to-json.tar.bz2
```

# WebAssembly

`c-to-json` also cross-compiles to WebAssembly with Emscripten. This is a
bigger job than the native build: the tool embeds clang's whole frontend, and
distro packages only ship native archives, so the frontend is compiled from
source once and cached under `~/.cache/c-to-json-wasm`.

```bash
$ make wasm       # fetch LLVM, build host tablegens, frontend, then link
$ make wasm-test  # run the test suite against the wasm build
$ build-wasm/bin/c-to-json foo.c --
```

Needs an activated `emsdk` (set `EMSDK=` if it is not at `~/Work/emsdk`) plus
`cmake` and `ninja`. Run time is dominated by how fast the host's V8 compiles
the 30MB module, so point `$NODE` at a current node if the one on `PATH` is
old.

`CTJ_WASM_ENV=web` builds a browser module instead of a node CLI: it exports
`createCToJSON`, is driven through `callMain()`, and carries clang's headers
and `dist-include/` preloaded into MEMFS.

# Installation

Installing is done by running
```shell
$ sudo make install
```

`DESTDIR` is optional and by default it targets `/usr/local`, you can override
it to install at the user level.

```shell
$ make install DESTDIR=dist/
```
