//===--- JsonBackend.h - OutputBackend impl wrapping llvm::json::OStream --===//
//
// Thin adapter so existing JSON output goes through the same OutputBackend
// interface that CborBackend implements. Holds a llvm::json::OStream and
// forwards each method one-for-one. os() exposes the underlying OStream
// for the JSON-only helpers in JSONNodeDumper that emit json::Object /
// json::Array values directly — those will be ported over time, but for
// now they keep working through this escape hatch.
//
//===----------------------------------------------------------------------===//

#ifndef C_TO_JSON_JSON_BACKEND_H
#define C_TO_JSON_JSON_BACKEND_H

#include "OutputBackend.h"

#include "llvm/Support/JSON.h"
#include "llvm/Support/raw_ostream.h"

namespace clang {

class JsonBackend : public OutputBackend {
  llvm::json::OStream JOS;

public:
  explicit JsonBackend(llvm::raw_ostream &Out, unsigned IndentSize = 0)
      : JOS(Out, IndentSize) {}

  llvm::json::OStream &os() { return JOS; }

  void attribute(llvm::StringRef K, llvm::StringRef V) override {
    JOS.attribute(K, V);
  }
  void attribute(llvm::StringRef K, int64_t V) override { JOS.attribute(K, V); }
  void attribute(llvm::StringRef K, uint64_t V) override {
    JOS.attribute(K, static_cast<int64_t>(V));
  }
  void attribute(llvm::StringRef K, double V) override { JOS.attribute(K, V); }
  void attribute(llvm::StringRef K, bool V) override { JOS.attribute(K, V); }

  void attributeBegin(llvm::StringRef K) override { JOS.attributeBegin(K); }
  void attributeEnd() override { JOS.attributeEnd(); }

  void objectBegin() override { JOS.objectBegin(); }
  void objectEnd() override { JOS.objectEnd(); }
  void arrayBegin() override { JOS.arrayBegin(); }
  void arrayEnd() override { JOS.arrayEnd(); }

  void value(llvm::StringRef V) override { JOS.value(V); }
  void value(int64_t V) override { JOS.value(V); }
  void value(uint64_t V) override { JOS.value(static_cast<int64_t>(V)); }
  void value(double V) override { JOS.value(V); }
  void value(bool V) override { JOS.value(V); }
  void valueNull() override { JOS.value(llvm::json::Value(nullptr)); }

  void flush() override { /* json::OStream writes through its raw_ostream */ }
};

} // namespace clang

#endif // C_TO_JSON_JSON_BACKEND_H
