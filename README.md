# C-AST serialization to JSON

With this tool we can serialize a C-file AST as a JSON document.

# Usage

Install clang-9.0 in the system so that `clang-config` is visible in the `PATH`.

Then, do the usual `cmake` magic:

```shell
$ mkdir build
$ cd build
$ cmake ..
$ make
```

This creates a file `c-to-json` binary in `build/bin`.


