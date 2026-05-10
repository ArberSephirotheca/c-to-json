//===--- CborBackend.cpp - RFC 8949 CBOR encoder --------------------------===//

#include "CborBackend.h"

#include <cassert>
#include <cstring>

using namespace clang;

namespace {

// CBOR major types occupy the high 3 bits of the initial byte.
constexpr uint8_t MAJOR_UNSIGNED = 0x00; // 0b000_xxxxx
constexpr uint8_t MAJOR_NEGATIVE = 0x20; // 0b001_xxxxx
constexpr uint8_t MAJOR_TEXT     = 0x60; // 0b011_xxxxx
constexpr uint8_t MAJOR_ARRAY    = 0x80; // 0b100_xxxxx
constexpr uint8_t MAJOR_MAP      = 0xA0; // 0b101_xxxxx

// Distinguished initial bytes used here.
constexpr uint8_t INDEF_ARRAY  = 0x9F; // major=array, info=31 (indefinite)
constexpr uint8_t INDEF_MAP    = 0xBF; // major=map,   info=31 (indefinite)
constexpr uint8_t SIMPLE_FALSE = 0xF4;
constexpr uint8_t SIMPLE_TRUE  = 0xF5;
constexpr uint8_t SIMPLE_NULL  = 0xF6;
constexpr uint8_t DOUBLE_TAG   = 0xFB; // major=simple, info=27 -> float64
constexpr uint8_t BREAK        = 0xFF;

inline uint16_t bswap16(uint16_t v) { return __builtin_bswap16(v); }
inline uint32_t bswap32(uint32_t v) { return __builtin_bswap32(v); }
inline uint64_t bswap64(uint64_t v) { return __builtin_bswap64(v); }

} // namespace

void CborBackend::writeByte(uint8_t B) {
  Out.write(reinterpret_cast<const char *>(&B), 1);
}

void CborBackend::writeRaw(const uint8_t *Bytes, size_t N) {
  Out.write(reinterpret_cast<const char *>(Bytes), N);
}

void CborBackend::writeHead(uint8_t MajorType, uint64_t Value) {
  if (Value < 24) {
    writeByte(MajorType | static_cast<uint8_t>(Value));
  } else if (Value <= 0xFFu) {
    writeByte(MajorType | 24);
    writeByte(static_cast<uint8_t>(Value));
  } else if (Value <= 0xFFFFu) {
    writeByte(MajorType | 25);
    uint16_t be = bswap16(static_cast<uint16_t>(Value));
    writeRaw(reinterpret_cast<const uint8_t *>(&be), 2);
  } else if (Value <= 0xFFFFFFFFu) {
    writeByte(MajorType | 26);
    uint32_t be = bswap32(static_cast<uint32_t>(Value));
    writeRaw(reinterpret_cast<const uint8_t *>(&be), 4);
  } else {
    writeByte(MajorType | 27);
    uint64_t be = bswap64(Value);
    writeRaw(reinterpret_cast<const uint8_t *>(&be), 8);
  }
}

void CborBackend::writeTextString(llvm::StringRef S) {
  writeHead(MAJOR_TEXT, S.size());
  writeRaw(reinterpret_cast<const uint8_t *>(S.data()), S.size());
}

void CborBackend::writeUnsigned(uint64_t V) {
  writeHead(MAJOR_UNSIGNED, V);
}

void CborBackend::writeSigned(int64_t V) {
  if (V >= 0) {
    writeHead(MAJOR_UNSIGNED, static_cast<uint64_t>(V));
  } else {
    // CBOR encodes negative N as major-1 with payload (-1 - N).
    // -(V+1) is well-defined here because V < 0 so V+1 is at most 0,
    // and INT64_MIN+1 fits in int64_t.
    writeHead(MAJOR_NEGATIVE, static_cast<uint64_t>(-(V + 1)));
  }
}

void CborBackend::writeDouble(double V) {
  static_assert(sizeof(double) == 8, "double must be IEEE 754 binary64");
  writeByte(DOUBLE_TAG);
  uint64_t bits;
  std::memcpy(&bits, &V, 8);
  bits = bswap64(bits);
  writeRaw(reinterpret_cast<const uint8_t *>(&bits), 8);
}

// ---- Public API ----

void CborBackend::attribute(llvm::StringRef K, llvm::StringRef V) {
  writeTextString(K);
  writeTextString(V);
}
void CborBackend::attribute(llvm::StringRef K, int64_t V) {
  writeTextString(K);
  writeSigned(V);
}
void CborBackend::attribute(llvm::StringRef K, uint64_t V) {
  writeTextString(K);
  writeUnsigned(V);
}
void CborBackend::attribute(llvm::StringRef K, double V) {
  writeTextString(K);
  writeDouble(V);
}
void CborBackend::attribute(llvm::StringRef K, bool V) {
  writeTextString(K);
  writeByte(V ? SIMPLE_TRUE : SIMPLE_FALSE);
}

void CborBackend::attributeBegin(llvm::StringRef K) {
  writeTextString(K);
}
void CborBackend::attributeEnd() {
  // No-op: CBOR has no per-attribute terminator. The value emitted between
  // attributeBegin and attributeEnd (one objectBegin/End, arrayBegin/End,
  // or scalar emit) closes the entry.
}

void CborBackend::objectBegin() {
  writeByte(INDEF_MAP);
  ContainerStack.push_back(IndefMap);
}
void CborBackend::objectEnd() {
  assert(!ContainerStack.empty() && ContainerStack.back() == IndefMap &&
         "objectEnd without matching objectBegin");
  ContainerStack.pop_back();
  writeByte(BREAK);
}
void CborBackend::arrayBegin() {
  writeByte(INDEF_ARRAY);
  ContainerStack.push_back(IndefArray);
}
void CborBackend::arrayBeginN(size_t N) {
  writeHead(MAJOR_ARRAY, static_cast<uint64_t>(N));
  ContainerStack.push_back(DefArray);
}
void CborBackend::arrayEnd() {
  assert(!ContainerStack.empty() &&
         (ContainerStack.back() == IndefArray ||
          ContainerStack.back() == DefArray) &&
         "arrayEnd without matching arrayBegin/arrayBeginN");
  ContainerKind K = ContainerStack.back();
  ContainerStack.pop_back();
  if (K == IndefArray)
    writeByte(BREAK);
  // DefArray needs no break byte; the header carried the count.
}

void CborBackend::value(llvm::StringRef V) { writeTextString(V); }
void CborBackend::value(int64_t V)        { writeSigned(V); }
void CborBackend::value(uint64_t V)       { writeUnsigned(V); }
void CborBackend::value(double V)         { writeDouble(V); }
void CborBackend::value(bool V) {
  writeByte(V ? SIMPLE_TRUE : SIMPLE_FALSE);
}
void CborBackend::valueNull() { writeByte(SIMPLE_NULL); }

void CborBackend::flush() { Out.flush(); }
