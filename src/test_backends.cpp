//===--- test_backends.cpp - Smoke test for OutputBackend impls -----------===//
//
// Drives the same emit() routine through JsonBackend and CborBackend so the
// JSON output is human-readable and the CBOR output can be hex-decoded by
// hand or fed into cbor.me / cbor-diag for verification. Also exercises
// OutputStreamer's deferred-array logic so a future port of JSONNodeDumper
// has a known-good baseline to lean on.
//
//===----------------------------------------------------------------------===//

#include "CborBackend.h"
#include "JsonBackend.h"
#include "OutputBackend.h"

#include "llvm/Support/Format.h"
#include "llvm/Support/raw_ostream.h"

#include <string>

using namespace clang;

namespace {

// A representative tree that exercises every primitive plus nested objects,
// arrays of scalars, and an attributeOnlyIfTrue. The same lambda is invoked
// against both backends.
template <typename Backend> void emit(Backend &B) {
  B.objectBegin();
  B.attribute("kind", llvm::StringRef("BinaryOperator"));
  B.attribute("opcode", llvm::StringRef("+"));
  B.attribute("count", static_cast<int64_t>(42));
  B.attribute("negative", static_cast<int64_t>(-7));
  B.attribute("big", static_cast<uint64_t>(1234567890123ULL));
  B.attribute("ratio", 3.14159);
  B.attribute("isUsed", true);
  B.attributeOnlyIfTrue("isReferenced", false); // should be skipped
  B.attributeOnlyIfTrue("isHidden", true);      // should appear

  B.attributeObject("range", [&] {
    B.attribute("file", llvm::StringRef("foo.cu"));
    B.attribute("line", static_cast<int64_t>(10));
    B.attribute("col", static_cast<int64_t>(3));
  });

  B.attributeArray("operands", [&] {
    B.value(llvm::StringRef("lhs"));
    B.value(llvm::StringRef("rhs"));
  });

  B.objectEnd();
}

void hexDump(llvm::raw_ostream &OS, llvm::StringRef Bytes) {
  for (unsigned char c : Bytes)
    OS << llvm::format("%02x ", static_cast<unsigned>(c));
}

// Drive emit() through OutputStreamer to confirm the deferred-children path
// works against the abstract backend. Three "Decl" children are added under
// the implicit "inner" array to exercise the first/middle/last lambda flow.
void emitViaStreamer(OutputBackend &B) {
  OutputStreamer S(B);
  S.AddChild([&] {
    B.attribute("kind", llvm::StringRef("TranslationUnitDecl"));
    S.AddChild([&] { B.attribute("kind", llvm::StringRef("FirstDecl")); });
    S.AddChild([&] { B.attribute("kind", llvm::StringRef("SecondDecl")); });
    S.AddChild([&] { B.attribute("kind", llvm::StringRef("ThirdDecl")); });
  });
}

} // namespace

int main() {
  llvm::raw_ostream &Out = llvm::outs();

  Out << "=== Direct emit, JSON ===\n";
  {
    JsonBackend JB(Out);
    emit(JB);
  }
  Out << "\n\n";

  Out << "=== Direct emit, CBOR (hex) ===\n";
  {
    std::string Buf;
    llvm::raw_string_ostream BufOS(Buf);
    CborBackend CB(BufOS);
    emit(CB);
    BufOS.flush();
    hexDump(Out, Buf);
    Out << "\n  (" << Buf.size() << " bytes)\n\n";
  }

  Out << "=== OutputStreamer + JSON ===\n";
  {
    JsonBackend JB(Out);
    emitViaStreamer(JB);
  }
  Out << "\n\n";

  Out << "=== OutputStreamer + CBOR (hex) ===\n";
  {
    std::string Buf;
    llvm::raw_string_ostream BufOS(Buf);
    CborBackend CB(BufOS);
    emitViaStreamer(CB);
    BufOS.flush();
    hexDump(Out, Buf);
    Out << "\n  (" << Buf.size() << " bytes)\n";
  }

  return 0;
}
