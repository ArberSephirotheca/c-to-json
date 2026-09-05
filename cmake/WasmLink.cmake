# Emscripten link settings, and the runtime files a LibTooling client needs.
#
# Two shapes, selected by CTJ_WASM_ENV:
#
#   node  a drop-in CLI. NODERAWFS hands clang the real filesystem, so the
#         .js behaves like the native binary -- same arguments, same paths,
#         same output -- and the existing test suite applies unchanged.
#
#   web   a sandboxed module. There is no host filesystem, so the headers
#         clang needs are baked into MEMFS at link time and the module is
#         driven through callMain() rather than run on load.

set(CTJ_WASM_ENV "node" CACHE STRING "Emscripten target environment: node or web")
set_property(CACHE CTJ_WASM_ENV PROPERTY STRINGS node web)
set(CTJ_WASM_LINK_OPT "-O2" CACHE STRING "Optimisation level for the wasm link step")

# Deliberately NOT setting ERROR_ON_UNDEFINED_SYMBOLS=0. Turning it off does
# not drop the references, it defers them to a runtime abort with no symbol
# name attached; a frontend library that is genuinely missing then shows up as
# an unexplained crash halfway through a parse instead of a link error naming
# the archive. If a symbol really is unreachable, the fix is to say so
# explicitly rather than to silence the whole link.
set(CTJ_WASM_LINK_FLAGS
  ${CTJ_WASM_LINK_OPT}
  # Clang's parser, Sema and the AST traversal in this tool are all deeply
  # recursive. Emscripten's default stack is 64KB, which a moderately nested
  # template blows through immediately; LLVM's usual escape hatch
  # (runWithSufficientStackSpace, which moves onto a fresh thread) is
  # unavailable with threads off, so the stack has to be big up front.
  -sSTACK_SIZE=8388608
  # A translation unit's ASTContext allocator grows unpredictably with the
  # size of the input, so the heap cannot be fixed at link time.
  -sALLOW_MEMORY_GROWTH=1
  -sMAXIMUM_MEMORY=4294967296
  # ToolOutputFile flushes in its destructor, after main returns.
  -sEXIT_RUNTIME=1)

if(CTJ_WASM_ENV STREQUAL "node")
  list(APPEND CTJ_WASM_LINK_FLAGS
    -sENVIRONMENT=node
    -sNODERAWFS=1
    # NODERAWFS mis-reports every standard stream as a terminal and then
    # cannot service the ioctl that follows. See the file for the detail --
    # without it the tool dies before parsing anything.
    "SHELL:--pre-js ${CMAKE_SOURCE_DIR}/src/wasm-node-pre.js")
elseif(CTJ_WASM_ENV STREQUAL "web")
  list(APPEND CTJ_WASM_LINK_FLAGS
    -sFORCE_FILESYSTEM=1
    -sMODULARIZE=1
    -sEXPORT_NAME=createCToJSON
    -sEXPORTED_RUNTIME_METHODS=FS,callMain
    -sINVOKE_RUN=0
    # Staged where a native install would put them, because that is where
    # clang looks: the driver derives its resource directory from argv[0]
    # (see wasm-pre.js), so /usr/bin/c-to-json implies /usr/lib/clang/N.
    #
    # SHELL: keeps each flag glued to its value. Without it CMake sees
    # `--preload-file` twice, removes the duplicate token, and leaves the
    # second path stranded as a bare input file -- em++ then fails looking
    # for a file literally named "<dir>@/usr/share/c-to-json/include".
    "SHELL:--preload-file ${CTJ_WASM_LLVM}/lib/clang/${CLANG_VERSION_MAJOR}@/usr/lib/clang/${CLANG_VERSION_MAJOR}"
    "SHELL:--preload-file ${CMAKE_SOURCE_DIR}/dist-include@/usr/share/c-to-json/include"
    "SHELL:--pre-js ${CMAKE_SOURCE_DIR}/src/wasm-pre.js")
else()
  message(FATAL_ERROR "CTJ_WASM_ENV must be 'node' or 'web', got '${CTJ_WASM_ENV}'")
endif()

target_link_options(c-to-json PRIVATE ${CTJ_WASM_LINK_FLAGS})
target_link_options(test-backends PRIVATE ${CTJ_WASM_LINK_OPT} -sEXIT_RUNTIME=1)

# The node build reads the resource directory off the real filesystem, and
# clang computes its path relative to argv[0]. Mirroring the install layout
# inside the build tree -- bin/c-to-json.js next to lib/clang/N -- is what
# makes `node build-wasm/bin/c-to-json.js foo.c --` find <stddef.h> with no
# extra flags, exactly as the native binary does.
if(CTJ_WASM_ENV STREQUAL "node")
  add_custom_command(TARGET c-to-json POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CTJ_WASM_LLVM}/lib/clang/${CLANG_VERSION_MAJOR}"
      "${CMAKE_BINARY_DIR}/lib/clang/${CLANG_VERSION_MAJOR}"
    COMMENT "Staging clang resource headers for the wasm CLI")

  # A `c-to-json` next to `c-to-json.js` that just runs it under node. Two
  # things depend on the tool being spelled without an extension: cu-to-json
  # execs "$PREFIX/bin/c-to-json", and the pytest suite looks for a file by
  # that name. Both work against the wasm build through this shim.
  # readlink -f rather than plain dirname: the CLI tests build a throwaway
  # PREFIX/bin whose c-to-json is a symlink to this one, and cu-to-json is
  # exec'd from there. Resolving to the real path keeps the .js findable from
  # any such symlink, and keeps the installed copy relocatable.
  # $NODE overrides the interpreter, and it is worth knowing about: the wasm
  # module is 30MB, and how long a run takes is dominated by how fast the
  # host's V8 compiles it. node 22 does an empty parse in 0.27s; node 17 --
  # long out of support, but still what some distros put on PATH -- takes
  # 8.9s for the identical work.
  file(WRITE "${CMAKE_BINARY_DIR}/bin/c-to-json"
"#!/bin/sh
# Generated by cmake/WasmLink.cmake -- runs the wasm build as a normal CLI.
self=$(readlink -f \"$0\" 2>/dev/null || echo \"$0\")
exec \"\${NODE:-node}\" \"$(dirname \"$self\")/c-to-json.js\" \"$@\"
")
  file(CHMOD "${CMAKE_BINARY_DIR}/bin/c-to-json"
       PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
                   GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
endif()

message(STATUS "wasm link (${CTJ_WASM_ENV}): ${CTJ_WASM_LINK_FLAGS}")
