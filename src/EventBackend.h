//===--- EventBackend.h - OutputBackend emitting a flat event stream ------===//
//
// A third OutputBackend beside JSON and CBOR. It writes the same document as
// a flat tag stream with its strings, numbers and keys lifted into parallel
// sections, so a consumer that wants an object graph can build one in a
// single pass instead of parsing text.
//
// Why, in one line: on a header-heavy CUDA dump the AST walk costs ~540ms
// cold and JSON text formatting adds ~275ms on top of it, which made
// formatting the largest item in faial's pipeline.
//
// Why not embind. The obvious alternative is to have C++ build the JavaScript
// objects directly through emscripten::val. That was built and measured, and
// it is *slower*: 1049ms against 850ms for JSON plus JSON.parse, because a
// val operation is not a bare call -- a handle-table slot, a refcount, a
// generic type dispatch and key marshalling per property, about 0.8us each
// across ~700k operations. Pure JavaScript building the same graph a property
// at a time is 24ms. So the crossing is not what costs; driving JavaScript
// object construction from C++ is. One crossing carrying bytes wins.
//
// Wire format, all integers little-endian. Sections are laid out in the order
// below, padded so each is naturally aligned.
//
//   header, 64 bytes
//     0  magic       "CTJE"
//     4  version     u32, currently 1
//     8  tagCount    u32
//    12  keyRefCount u32   (one per Key tag)
//    16  numCount    u32
//    20  strCount    u32
//    24  keyCount    u32   (distinct spellings)
//    28  keyIdWidth  u32   (1 while the interned set fits in a byte, else 2)
//    32  asciiOnly   u32   (see below)
//    36  tagsOff     u32
//    40  keyRefsOff  u32
//    44  numsOff     u32   (8-aligned)
//    48  strSpansOff u32   (strCount pairs of u32: byte offset, byte length)
//    52  strBlobOff  u32
//    56  keySpansOff u32   (keyCount pairs of u32, into the key blob)
//    60  keyBlobOff  u32
//
//   tags      u8[tagCount]
//   keyRefs   u8 or u16 [keyRefCount]
//   nums      f64[numCount]
//   strSpans  u32[2 * strCount]
//   strBlob   bytes
//   keySpans  u32[2 * keyCount]
//   keyBlob   bytes
//
// A value is whatever the next tag says, and the sections are read in order,
// each with its own cursor. An object is Key/value pairs until ObjectEnd; an
// array is values until ArrayEnd. That is the whole grammar -- with explicit
// end tags the writer needs no container stack at all, which is what makes
// this simpler than CborBackend rather than harder.
//
// asciiOnly reports that every byte of the string blob is < 0x80, so a
// decoder may decode the blob once and take substrings by the byte offsets
// above. When it is 0 those offsets are still byte offsets, but they no
// longer line up with JavaScript's UTF-16 indices, and a decoder has to
// decode each span separately.
//
//===----------------------------------------------------------------------===//

#ifndef C_TO_JSON_EVENT_BACKEND_H
#define C_TO_JSON_EVENT_BACKEND_H

#include "OutputBackend.h"

#include "llvm/ADT/StringMap.h"
#include "llvm/Support/raw_ostream.h"

#include <cstdint>
#include <string>
#include <vector>

namespace clang {
inline namespace c2j_dumper {

class EventBackend : public OutputBackend {
public:
  enum Tag : uint8_t {
    T_Null = 0,
    T_False = 1,
    T_True = 2,
    T_Int = 3,
    T_Double = 4,
    T_String = 5,
    T_ArrayBegin = 6,
    T_ArrayEnd = 7,
    T_ObjectBegin = 8,
    T_ObjectEnd = 9,
    T_Key = 10,
  };

  static constexpr uint32_t Version = 1;
  static constexpr size_t HeaderSize = 64;

  explicit EventBackend(llvm::raw_ostream &Out) : Out(Out) {}

  void attribute(llvm::StringRef K, llvm::StringRef V) override {
    attributeBegin(K);
    value(V);
  }
  void attribute(llvm::StringRef K, int64_t V) override {
    attributeBegin(K);
    value(V);
  }
  void attribute(llvm::StringRef K, uint64_t V) override {
    attributeBegin(K);
    value(V);
  }
  void attribute(llvm::StringRef K, double V) override {
    attributeBegin(K);
    value(V);
  }
  void attribute(llvm::StringRef K, bool V) override {
    attributeBegin(K);
    value(V);
  }

  void attributeBegin(llvm::StringRef K) override {
    Tags.push_back(T_Key);
    KeyRefs.push_back(internKey(K));
  }
  // The key is already in the stream, so there is nothing to close.
  void attributeEnd() override {}

  void objectBegin() override { Tags.push_back(T_ObjectBegin); }
  void objectEnd() override { Tags.push_back(T_ObjectEnd); }
  void arrayBegin() override { Tags.push_back(T_ArrayBegin); }
  // The end tag says where an array stops, so the count buys nothing.
  void arrayBeginN(size_t /*N*/) override { Tags.push_back(T_ArrayBegin); }
  void arrayEnd() override { Tags.push_back(T_ArrayEnd); }

  void value(llvm::StringRef V) override {
    Tags.push_back(T_String);
    addString(V);
  }
  // Both integer widths land in the same f64 section: a consumer in
  // JavaScript has one number type, and this is the conversion JSON.parse
  // would have applied to the token the JSON backend would have written --
  // including where both lose precision above 2^53.
  void value(int64_t V) override {
    Tags.push_back(T_Int);
    Nums.push_back(static_cast<double>(V));
  }
  void value(uint64_t V) override {
    Tags.push_back(T_Int);
    Nums.push_back(static_cast<double>(V));
  }
  void value(double V) override {
    Tags.push_back(T_Double);
    Nums.push_back(V);
  }
  void value(bool V) override { Tags.push_back(V ? T_True : T_False); }
  void valueNull() override { Tags.push_back(T_Null); }

  // Nothing reaches the stream until here: the header cannot be written
  // until the counts are known.
  void flush() override;

private:
  llvm::raw_ostream &Out;

  std::vector<uint8_t> Tags;
  std::vector<uint32_t> KeyRefs;
  std::vector<double> Nums;
  std::vector<uint32_t> StrSpans; // offset, length, offset, length, ...
  std::string StrBlob;
  std::vector<uint32_t> KeySpans;
  std::string KeyBlob;
  llvm::StringMap<uint32_t> KeyIds;
  bool AllAscii = true;
  bool Flushed = false;

  uint32_t internKey(llvm::StringRef K);
  void addString(llvm::StringRef V);
};

} // inline namespace c2j_dumper
} // namespace clang

#endif // C_TO_JSON_EVENT_BACKEND_H
