//===--- CborBackend.h - OutputBackend impl emitting RFC 8949 CBOR --------===//
//
// Streaming CBOR encoder. Uses indefinite-length maps (0xBF…0xFF) and arrays
// (0x9F…0xFF) so the producer never needs to know container element counts
// up front — the same property JSON has and that NodeStreamer / OutputStreamer
// rely on. No DOM is held; every call writes directly to the underlying
// raw_ostream.
//
//===----------------------------------------------------------------------===//

#ifndef C_TO_JSON_CBOR_BACKEND_H
#define C_TO_JSON_CBOR_BACKEND_H

#include "OutputBackend.h"

#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/raw_ostream.h"

#include <cstdint>

namespace clang {
inline namespace c2j_dumper {

class CborBackend : public OutputBackend {
  llvm::raw_ostream &Out;

  // Container-stack tracking — used to (a) assert that begin/end calls are
  // matched correctly, and (b) decide whether arrayEnd needs to write a
  // CBOR break byte. Indefinite-length forms terminate with 0xFF;
  // definite-length forms (header carries the element count) do not.
  enum ContainerKind : uint8_t { IndefMap, IndefArray, DefArray };
  llvm::SmallVector<ContainerKind, 32> ContainerStack;

  void writeByte(uint8_t B);
  void writeRaw(const uint8_t *Bytes, size_t N);
  // Encodes "major-type | length-prefix" — the standard CBOR head encoding
  // shared by unsigned ints, negative ints, byte strings, text strings,
  // arrays, and maps. The MajorType argument is pre-shifted into bits 7:5.
  void writeHead(uint8_t MajorType, uint64_t Value);
  void writeTextString(llvm::StringRef S);
  void writeUnsigned(uint64_t V);
  void writeSigned(int64_t V);
  void writeDouble(double V);

public:
  explicit CborBackend(llvm::raw_ostream &Out) : Out(Out) {}
  ~CborBackend() override = default;

  void attribute(llvm::StringRef K, llvm::StringRef V) override;
  void attribute(llvm::StringRef K, int64_t V) override;
  void attribute(llvm::StringRef K, uint64_t V) override;
  void attribute(llvm::StringRef K, double V) override;
  void attribute(llvm::StringRef K, bool V) override;

  void attributeBegin(llvm::StringRef K) override;
  void attributeEnd() override;

  void objectBegin() override;
  void objectEnd() override;
  void arrayBegin() override;
  void arrayBeginN(size_t N) override;
  void arrayEnd() override;

  void value(llvm::StringRef V) override;
  void value(int64_t V) override;
  void value(uint64_t V) override;
  void value(double V) override;
  void value(bool V) override;
  void valueNull() override;

  void flush() override;
};

} // inline namespace c2j_dumper
} // namespace clang

#endif // C_TO_JSON_CBOR_BACKEND_H
