// Stubs to let MSYS2's prebuilt clang static archives (e.g. libclangSema.a)
// resolve their __imp_ references without linking against libLLVM-N.dll.a.
//
// The archives were compiled assuming libLLVM is a DLL, so they emit
// indirect calls through __imp_<sym>. We don't ship the LLVM DLL with our
// binary, but the regular non-imp symbol IS provided by the LLVM static
// archives we already link. Defining __imp_<sym> as a pointer to that
// symbol satisfies ld and routes the call to the static implementation.
//
// This file is only compiled on MINGW (see src/CMakeLists.txt).

#include <string_view>

namespace llvm {
char *itaniumDemangle(std::string_view, bool);
}

extern "C" {
char *(*
    __imp__ZN4llvm15itaniumDemangleESt17basic_string_viewIcSt11char_traitsIcEEb)(
    std::string_view, bool) = &llvm::itaniumDemangle;
}
