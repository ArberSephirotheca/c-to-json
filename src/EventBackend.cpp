//===--- EventBackend.cpp -------------------------------------------------===//

#include "EventBackend.h"

#include <cstring>

using namespace clang;

namespace {

void appendU32(std::string &Buf, uint32_t V) {
  const uint8_t Bytes[4] = {
      static_cast<uint8_t>(V), static_cast<uint8_t>(V >> 8),
      static_cast<uint8_t>(V >> 16), static_cast<uint8_t>(V >> 24)};
  Buf.append(reinterpret_cast<const char *>(Bytes), 4);
}

void writeU32(std::string &Buf, size_t At, uint32_t V) {
  Buf[At + 0] = static_cast<char>(V);
  Buf[At + 1] = static_cast<char>(V >> 8);
  Buf[At + 2] = static_cast<char>(V >> 16);
  Buf[At + 3] = static_cast<char>(V >> 24);
}

void padTo(std::string &Buf, size_t Alignment) {
  while (Buf.size() % Alignment)
    Buf.push_back('\0');
}

} // namespace

uint32_t EventBackend::internKey(llvm::StringRef K) {
  auto It = KeyIds.find(K);
  if (It != KeyIds.end())
    return It->second;
  uint32_t Id = static_cast<uint32_t>(KeySpans.size() / 2);
  KeySpans.push_back(static_cast<uint32_t>(KeyBlob.size()));
  KeySpans.push_back(static_cast<uint32_t>(K.size()));
  KeyBlob.append(K.data(), K.size());
  KeyIds.insert({K, Id});
  return Id;
}

void EventBackend::addString(llvm::StringRef V) {
  StrSpans.push_back(static_cast<uint32_t>(StrBlob.size()));
  StrSpans.push_back(static_cast<uint32_t>(V.size()));
  if (AllAscii)
    for (char C : V)
      if (static_cast<unsigned char>(C) >= 0x80) {
        AllAscii = false;
        break;
      }
  StrBlob.append(V.data(), V.size());
}

void EventBackend::flush() {
  // The dumper calls flush() and the library calls it again after; writing
  // the stream twice would double the payload.
  if (Flushed)
    return;
  Flushed = true;

  const uint32_t KeyCount = static_cast<uint32_t>(KeySpans.size() / 2);
  // One byte per key reference while the interned set fits, which it does at
  // 179 distinct spellings in the dumper today. Widening is automatic rather
  // than a limit a future attribute could quietly cross.
  const uint32_t KeyIdWidth = KeyCount <= 256 ? 1u : 2u;

  std::string Buf;
  Buf.resize(HeaderSize, '\0');
  std::memcpy(&Buf[0], "CTJE", 4);

  const uint32_t TagsOff = static_cast<uint32_t>(Buf.size());
  Buf.append(reinterpret_cast<const char *>(Tags.data()), Tags.size());

  padTo(Buf, KeyIdWidth);
  const uint32_t KeyRefsOff = static_cast<uint32_t>(Buf.size());
  for (uint32_t Id : KeyRefs) {
    Buf.push_back(static_cast<char>(Id));
    if (KeyIdWidth == 2)
      Buf.push_back(static_cast<char>(Id >> 8));
  }

  // f64 has to be 8-aligned for the consumer to view it as a Float64Array
  // without copying.
  padTo(Buf, 8);
  const uint32_t NumsOff = static_cast<uint32_t>(Buf.size());
  Buf.append(reinterpret_cast<const char *>(Nums.data()),
             Nums.size() * sizeof(double));

  padTo(Buf, 4);
  const uint32_t StrSpansOff = static_cast<uint32_t>(Buf.size());
  for (uint32_t V : StrSpans)
    appendU32(Buf, V);

  const uint32_t StrBlobOff = static_cast<uint32_t>(Buf.size());
  Buf.append(StrBlob);

  padTo(Buf, 4);
  const uint32_t KeySpansOff = static_cast<uint32_t>(Buf.size());
  for (uint32_t V : KeySpans)
    appendU32(Buf, V);

  const uint32_t KeyBlobOff = static_cast<uint32_t>(Buf.size());
  Buf.append(KeyBlob);

  writeU32(Buf, 4, Version);
  writeU32(Buf, 8, static_cast<uint32_t>(Tags.size()));
  writeU32(Buf, 12, static_cast<uint32_t>(KeyRefs.size()));
  writeU32(Buf, 16, static_cast<uint32_t>(Nums.size()));
  writeU32(Buf, 20, static_cast<uint32_t>(StrSpans.size() / 2));
  writeU32(Buf, 24, KeyCount);
  writeU32(Buf, 28, KeyIdWidth);
  writeU32(Buf, 32, AllAscii ? 1u : 0u);
  writeU32(Buf, 36, TagsOff);
  writeU32(Buf, 40, KeyRefsOff);
  writeU32(Buf, 44, NumsOff);
  writeU32(Buf, 48, StrSpansOff);
  writeU32(Buf, 52, StrBlobOff);
  writeU32(Buf, 56, KeySpansOff);
  writeU32(Buf, 60, KeyBlobOff);

  Out << Buf;
  Out.flush();
}
