# C-AST serialization to JSON

This tool serializes the AST of a C file as a JSON object.

### [Download `c-to-json-bin.tar.bz2` for Linux x86-64bits](https://gitlab.com/umb-svl/c-to-json/-/jobs/artifacts/master/raw/build/c-to-json-bin.tar.bz2?job=build&inline=false)
### [Download `c-to-json_1.0.0_amd64.deb` for Debian/Ubuntu/PopOS! x86-64bits](https://gitlab.com/umb-svl/c-to-json/-/jobs/artifacts/master/raw/build/c-to-json_1.0.0_amd64.deb?job=build&inline=false)

# Build from source (Ubuntu 22.04)

**Requires LLVM 15.0 or higher**

```bash
$ apt-get install -y \
      llvm-15-dev \
      libclang-15-dev \
      build-essential \
      zlib1g-dev \
      m4 \
      git \
      lld \
      ninja-build \
      cmake \
      upx-ucl \
      python3
$ make       # compiles c-to-json
$ make bdist # generates the binary distribution
$ ls build/c-to-json-bin.tar.bz2 # should generate a c-to-json.tar.bz2
```

# Installation

Installing is done by running
```shell
$ sudo make install
```

`DESTDIR` is optional and by default it targets `/usr/local`, you can override
it to install at the user level.

```shell
$ make install DESTDIR=dist/
$ tree dist
dist
├── bin
│   ├── c-to-json
│   └── cu-to-json
└── share
    └── c-to-json
        └── include
            ├── cuda_curand.h
            ├── cuda.h
            ├── cuda_textures.h
            ├── stdarg.h
            └── stddef.h
4 directories, 7 files
```
