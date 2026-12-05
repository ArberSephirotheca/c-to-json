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

#include "llvm/ADT/SmallString.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/raw_ostream.h"

#include <cmath>

namespace clang {
inline namespace c2j_dumper {

namespace c2j_detail {
// Formats a double so the resulting JSON token is always parseable as a
// floating-point number (i.e. contains '.', 'e', or 'E'), even when the
// value is integer-valued. llvm::json::OStream::value(double) routes
// through %g and would emit "1" for 1.0, which OCaml's Yojson and similar
// parsers then decode as Int instead of Float — losing the float type
// tag and breaking type-stable consumers.
inline void writeJsonDouble(llvm::raw_ostream &OS, double V) {
  if (std::isnan(V) || std::isinf(V)) {
    // JSON has no representation for nan/inf; match LLVM's behaviour by
    // letting the bare token through. Downstream parsers will reject it,
    // but that's true regardless of the .0 fix-up below.
    OS << llvm::format("%g", V);
    return;
  }
  llvm::SmallString<32> Buf;
  llvm::raw_svector_ostream BOS(Buf);
  BOS << llvm::format("%.17g", V);
  bool HasFloatMarker = false;
  for (char C : Buf) {
    if (C == '.' || C == 'e' || C == 'E') { HasFloatMarker = true; break; }
  }
  OS << Buf;
  if (!HasFloatMarker)
    OS << ".0";
}
} // namespace c2j_detail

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
  void attribute(llvm::StringRef K, double V) override {
    JOS.attributeBegin(K);
    JOS.rawValue([V](llvm::raw_ostream &OS) { c2j_detail::writeJsonDouble(OS, V); });
    JOS.attributeEnd();
  }
  void attribute(llvm::StringRef K, bool V) override { JOS.attribute(K, V); }

  void attributeBegin(llvm::StringRef K) override { JOS.attributeBegin(K); }
  void attributeEnd() override { JOS.attributeEnd(); }

  void objectBegin() override { JOS.objectBegin(); }
  void objectEnd() override { JOS.objectEnd(); }
  void arrayBegin() override { JOS.arrayBegin(); }
  // JSON has no definite-length form; element count is ignored.
  void arrayBeginN(size_t /*N*/) override { JOS.arrayBegin(); }
  void arrayEnd() override { JOS.arrayEnd(); }

  void value(llvm::StringRef V) override { JOS.value(V); }
  void value(int64_t V) override { JOS.value(V); }
  void value(uint64_t V) override { JOS.value(static_cast<int64_t>(V)); }
  void value(double V) override {
    JOS.rawValue([V](llvm::raw_ostream &OS) { c2j_detail::writeJsonDouble(OS, V); });
  }
  void value(bool V) override { JOS.value(V); }
  void valueNull() override { JOS.value(llvm::json::Value(nullptr)); }

  void flush() override { /* json::OStream writes through its raw_ostream */ }
};

} // inline namespace c2j_dumper
} // namespace clang

#endif // C_TO_JSON_JSON_BACKEND_H
