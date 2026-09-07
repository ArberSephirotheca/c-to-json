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
#         called rather than run: `Module.ctjRun(request)` (src/Library.h,
#         src/wasm-api.js), with callMain() still exported for a caller that
#         has not moved yet.

# CTJ_WASM_ENV is declared in WasmLLVM.cmake, which runs early enough for the
# source list to read it.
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
  -sMAXIMUM_MEMORY=4294967296)

if(CTJ_WASM_ENV STREQUAL "node")
  list(APPEND CTJ_WASM_LINK_FLAGS
    -sENVIRONMENT=node
    # A CLI is a process: it runs once and its exit status is the answer, so
    # the runtime has to tear down and hand that status to node. (An earlier
    # comment justified this flag by ToolOutputFile flushing "after main
    # returns" -- it does not, the destructor runs at the end of main's scope.
    # The reason is the exit status, and it applies only to this build.)
    -sEXIT_RUNTIME=1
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
    # The module is called, not run, so it must survive its own calls. With
    # EXIT_RUNTIME=1 the first callMain() tore the runtime down and the second
    # threw "null function or function signature mismatch" -- a page analysing
    # a second kernel crashed. The entry point in src/Library.cpp never exits
    # at all; this also keeps the older callMain() path re-entrant for a
    # caller still on it.
    -sEXIT_RUNTIME=0
    # ctj_* is the entry point (src/Library.h); malloc/free carry the request
    # in and main stays for callMain()'s sake.
    -sEXPORTED_FUNCTIONS=_main,_malloc,_free,_ctj_run,_ctj_result_status,_ctj_result_data,_ctj_result_size,_ctj_result_diagnostics,_ctj_result_free
    # Beyond FS/callMain: what src/wasm-api.js needs to marshal a call.
    # Naming them here is also what keeps them in the output at all -- the
    # JS-library pruning runs before --post-js is appended.
    -sEXPORTED_RUNTIME_METHODS=FS,callMain,stringToUTF8,UTF8ToString,lengthBytesUTF8,HEAPU8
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
    "SHELL:--pre-js ${CMAKE_SOURCE_DIR}/src/wasm-pre.js"
    "SHELL:--post-js ${CMAKE_SOURCE_DIR}/src/wasm-api.js")
endif()

# Repeated from the compile options on purpose. emcc picks which variant of a
# prebuilt system library to link from the *link* command line, so a link that
# does not mention -fno-rtti can hand RTTI-built objects to non-RTTI ones. It
# links clean and fails when called; see the RTTI section in wasm.md for the
# case that found it.
if(NOT CTJ_WASM_RTTI)
  list(APPEND CTJ_WASM_LINK_FLAGS -fno-rtti)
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
