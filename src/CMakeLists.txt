cmake_minimum_required(VERSION 3.10)

# Two ways to find the frontend. The native build asks llvm-config, as it
# always has. A wasm cross build cannot: llvm-config in a wasm tree is a wasm
# module the host cannot run, so WasmLLVM reads the same facts off the build
# tree instead. Both paths leave the same variables behind, so everything
# below this point is shared.
if(EMSCRIPTEN)
  include(WasmLLVM)
else()
  find_package(LLVM REQUIRED)
  find_package(LibClang REQUIRED)
  find_package(Clang REQUIRED)
  find_package(ZLIB REQUIRED)
  find_package(Curses REQUIRED)
  find_package(ZSTD REQUIRED)
endif()

include_directories(${LLVM_INCLUDE_DIRS})
include_directories(${CLANG_INCLUDE_DIRS})


set(APP_SRC
  CToJSON.cpp
  CborBackend.cpp
  EventBackend.cpp
  JSONNodeDumper.cpp
  LaunchAnalysis.cpp
  Library.cpp
)

set(BACKEND_TEST_SRC
  test_backends.cpp
  CborBackend.cpp
)

if(MINGW)
  list(APPEND APP_SRC win-imp-stubs.cpp)
endif()


# remove trailing whitespaces (the wasm path leaves this empty, and STRIP
# rejects an empty argument list)
if(LLVM_LDFLAGS)
  string(STRIP ${LLVM_LDFLAGS} LLVM_LDFLAGS)
endif()

add_executable(c-to-json ${APP_SRC})
add_executable(test-backends ${BACKEND_TEST_SRC})

# LLVM 22+ introduces circular static-library dependencies (e.g. clangDriver
# pulls in DependencyScanning which pulls in Tooling which pulls in Driver).
# Wrap CLANG_LIBS in --start-group/--end-group on GNU ld so the linker does
# multiple passes. macOS/ld64 doesn't need this and doesn't accept the flag.
if(${CLANG_VERSION_MAJOR} GREATER_EQUAL 22 AND NOT APPLE AND NOT MSVC)
  set(CLANG_LIBS_GROUPED -Wl,--start-group ${CLANG_LIBS} -Wl,--end-group)
else()
  set(CLANG_LIBS_GROUPED ${CLANG_LIBS})
endif()

set(COMMON_LINK_LIBS
  ${CLANG_LIBS_GROUPED}
  ${LLVM_LIBS_CORE}
  ${LLVM_LDFLAGS}
  ${ZSTD_LDFLAGS}
  ${ZLIB_LIBRARIES}
  ${CURSES_LIBRARIES}
  ${ZSTD_LIBRARY})

if(MINGW)
  # MSYS2's prebuilt libclangSema.a was compiled expecting libLLVM as a
  # DLL, so it carries __imp_ references (e.g. for llvm::itaniumDemangle).
  # We don't want to depend on libLLVM-N.dll at runtime, so instead of
  # linking it we provide the missing __imp_ pointers ourselves in
  # win-imp-stubs.cpp -- they alias the same symbols already present in
  # libLLVMDemangle.a / friends.
  #
  # Defining LLVM_BUILD_STATIC for our own TUs prevents the demangle
  # header (DEMANGLE_ABI in llvm/Demangle/DemangleConfig.h, which lacks
  # the MinGW exception that LLVM_ABI has) from generating any further
  # __imp_ refs in *our* code.
  #
  # NoneLoc statics inside clang::*ParmDecl::getDefaultArgument() end up
  # in mismatched COFF sections (.bss vs .data) between libclangFrontend.a
  # and our TUs, defeating COMDAT folding on MinGW ld; allow the
  # duplicates. Finally, libclangDriver and libLLVMSupport call into
  # version.dll and ntdll on Windows.
  add_compile_definitions(LLVM_BUILD_STATIC)
  list(APPEND COMMON_LINK_LIBS
    -Wl,--allow-multiple-definition
    version
    ntdll)
endif()

target_link_libraries(c-to-json ${COMMON_LINK_LIBS})
if(EMSCRIPTEN)
  # test-backends only calls into raw_ostream/format, and linking the whole
  # frontend into it would double the most expensive step of the build for no
  # reason. The native build can afford to be sloppy here; a 60MB wasm link
  # cannot.
  target_link_libraries(test-backends ${LLVM_LIBS_CORE})
else()
  target_link_libraries(test-backends ${COMMON_LINK_LIBS})
endif()

if(EMSCRIPTEN)
  include(WasmLink)
endif()

