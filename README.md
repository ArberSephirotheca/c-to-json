# C-AST serialization to JSON

This tool serializes the AST of a C file as a JSON object.

# Usage

**Install clang-9.0 in the system so that `clang-config` is visible in the `PATH`.**

Follow [step 0 of this tutorial](https://clang.llvm.org/docs/LibASTMatchersTutorial.html)
if you need help installing Clang system-wide.

```shell
$ make
```

This creates a file `c-to-json` binary in the base directory.


