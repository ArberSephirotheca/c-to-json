# Locate a wasm-compiled LLVM/Clang, as produced by scripts/build-wasm.sh.
#
# FindLLVM/FindLibClang both work by running `llvm-config`, which is fine for
# a native build and impossible for a cross build: the llvm-config in a wasm
# tree is itself a wasm module.  So the cross path skips those modules and
# reads the same facts straight off the build tree, then defines the variables
# src/CMakeLists.txt expects -- CLANG_LIBS, LLVM_LIBS_CORE, LLVM_LDFLAGS,
# CLANG_VERSION_MAJOR -- so the link line downstream is spelled identically in
# both builds.
#
# Inputs:
#   CTJ_WASM_LLVM      the wasm LLVM build directory (has lib/, include/)
#   CTJ_WASM_LLVM_SRC  the llvm-project source root (has llvm/, clang/)

# Which shape the wasm build takes. Declared here rather than in WasmLink,
# which is included at the end of src/CMakeLists.txt -- too late for the
# source list to ask, and the val backend is web-only.
set(CTJ_WASM_ENV "node" CACHE STRING "Emscripten target environment: node or web")
set_property(CACHE CTJ_WASM_ENV PROPERTY STRINGS node web)
if(NOT CTJ_WASM_ENV STREQUAL "node" AND NOT CTJ_WASM_ENV STREQUAL "web")
  message(FATAL_ERROR "CTJ_WASM_ENV must be 'node' or 'web', got '${CTJ_WASM_ENV}'")
endif()

if(NOT CTJ_WASM_LLVM)
  message(FATAL_ERROR
    "CTJ_WASM_LLVM is unset. Build the wasm frontend first:\n"
    "  scripts/build-wasm.sh llvm")
endif()

if(NOT EXISTS "${CTJ_WASM_LLVM}/lib/libclangTooling.a")
  message(FATAL_ERROR
    "No libclangTooling.a under ${CTJ_WASM_LLVM}/lib -- "
    "run `scripts/build-wasm.sh llvm`.")
endif()

# A build tree splits its headers in two: the checked-in ones stay in the
# source, the tablegen'd ones (AttrList.inc, DiagnosticSemaKinds.inc, ...)
# land in the build dir.  Both halves are needed, for llvm and for clang.
set(LLVM_INCLUDE_DIRS
  "${CTJ_WASM_LLVM}/include"
  "${CTJ_WASM_LLVM_SRC}/llvm/include")
set(CLANG_INCLUDE_DIRS
  "${CTJ_WASM_LLVM}/tools/clang/include"
  "${CTJ_WASM_LLVM_SRC}/clang/include")

foreach(dir ${LLVM_INCLUDE_DIRS} ${CLANG_INCLUDE_DIRS})
  if(NOT EXISTS "${dir}")
    message(FATAL_ERROR "Expected include directory is missing: ${dir}")
  endif()
endforeach()

# Read the version out of the generated config header rather than asking
# llvm-config, for the reason above.
file(READ "${CTJ_WASM_LLVM}/include/llvm/Config/llvm-config.h" _llvm_config_h)
string(REGEX MATCH "#define LLVM_VERSION_MAJOR ([0-9]+)" _ "${_llvm_config_h}")
set(CLANG_VERSION_MAJOR "${CMAKE_MATCH_1}")
if(NOT CLANG_VERSION_MAJOR)
  message(FATAL_ERROR "Could not read LLVM_VERSION_MAJOR from ${CTJ_WASM_LLVM}")
endif()

# Glob rather than enumerate.  The native path names each clang library
# explicitly and guards the newer ones on CLANG_VERSION_MAJOR; here the build
# tree already tells us exactly which archives exist, so there is nothing to
# guess and no version guard to keep in sync.  Unreferenced archives cost
# nothing: wasm-ld only pulls the members it needs.
file(GLOB CLANG_LIBS "${CTJ_WASM_LLVM}/lib/libclang*.a")
file(GLOB LLVM_LIBS_CORE "${CTJ_WASM_LLVM}/lib/libLLVM*.a")

if(NOT CLANG_LIBS OR NOT LLVM_LIBS_CORE)
  message(FATAL_ERROR "No static archives found in ${CTJ_WASM_LLVM}/lib")
endif()

# Nothing to pass: the wasm LLVM is built with zlib/zstd/terminfo/libxml2 off
# precisely so that there are no host system libraries to link against.
set(LLVM_LDFLAGS "")

# RTTI has to match, and the answer differs between the two builds.
#
# Upstream LLVM defaults to -fno-rtti, so its archives emit no typeinfo for
# the polymorphic classes this project instantiates from headers --
# cl::GenericOptionValue (via every cl::opt) and format_object_base (via
# llvm::format). Compiling our own translation units with RTTI on then leaves
# their vtables referencing typeinfo nothing defines, and the link fails on
# exactly those two symbols.
#
# The native build never hits this because Debian and Ubuntu ship LLVM built
# with RTTI on (`llvm-config --has-rtti` says YES), so the typeinfo is there.
# Nothing here needs C++ RTTI of its own -- the casts are all llvm::isa /
# dyn_cast, which are LLVM's own mechanism -- so matching whatever the
# frontend was built with is free.
#
# The flag has to reach the *link* as well, not only the compile. Emscripten
# ships one system library per ABI variant and picks between them from the
# link command line: with RTTI unmentioned there it hands out libembind-rtti.a
# while our own objects are -fno-rtti, and the two then disagree about what
# identifies a type. embind registers std::string under one id and looks it up
# under the other, so every bound function fails at call time with "Cannot
# call <f> due to unbound types" -- naming no types, because disabling RTTI is
# also what drops the names. It links clean; it only breaks when called.
file(READ "${CTJ_WASM_LLVM}/CMakeCache.txt" _llvm_cache)
if(_llvm_cache MATCHES "LLVM_ENABLE_RTTI:BOOL=ON")
  message(STATUS "wasm LLVM was built with RTTI")
  set(CTJ_WASM_RTTI ON)
else()
  message(STATUS "wasm LLVM was built without RTTI; compiling with -fno-rtti")
  add_compile_options(-fno-rtti)
  set(CTJ_WASM_RTTI OFF)
endif()

list(LENGTH CLANG_LIBS _n_clang)
list(LENGTH LLVM_LIBS_CORE _n_llvm)
message(STATUS "wasm LLVM ${CLANG_VERSION_MAJOR} at ${CTJ_WASM_LLVM}: "
               "${_n_clang} clang + ${_n_llvm} llvm archives")
