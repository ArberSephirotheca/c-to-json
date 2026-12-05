//===--- OutputBackend.h - Pluggable output backend for AST dumping -------===//
//
// Abstract sink that JSON and CBOR (and any future format) implement so the
// AST-walking machinery can be reused without coupling to a wire format.
// The API mirrors the subset of llvm::json::OStream used by JSONNodeDumper,
// so porting visitor bodies is a textual swap of the receiver type.
//
//===----------------------------------------------------------------------===//

#ifndef C_TO_JSON_OUTPUT_BACKEND_H
#define C_TO_JSON_OUTPUT_BACKEND_H

#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"

#include <cstdint>
#include <functional>
#include <string>

namespace clang {
inline namespace c2j_dumper {

class OutputBackend {
public:
  virtual ~OutputBackend() = default;

  // Key/value pair inside an object. Must be called between objectBegin/End.
  virtual void attribute(llvm::StringRef Key, llvm::StringRef Value) = 0;
  virtual void attribute(llvm::StringRef Key, int64_t Value) = 0;
  virtual void attribute(llvm::StringRef Key, uint64_t Value) = 0;
  virtual void attribute(llvm::StringRef Key, double Value) = 0;
  virtual void attribute(llvm::StringRef Key, bool Value) = 0;

  // Open a named slot whose value is opened separately (typically followed
  // by objectBegin/arrayBegin or a single value/scalar emit, then End).
  virtual void attributeBegin(llvm::StringRef Key) = 0;
  virtual void attributeEnd() = 0;

  virtual void objectBegin() = 0;
  virtual void objectEnd() = 0;
  virtual void arrayBegin() = 0;
  // Open an array whose element count is known up front. CBOR can then emit
  // a definite-length header (smaller, lets the decoder pre-allocate);
  // JSON ignores N. The matching arrayEnd() works for both forms.
  virtual void arrayBeginN(size_t N) = 0;
  virtual void arrayEnd() = 0;

  // Bare values, used inside arrays.
  virtual void value(llvm::StringRef V) = 0;
  virtual void value(int64_t V) = 0;
  virtual void value(uint64_t V) = 0;
  virtual void value(double V) = 0;
  virtual void value(bool V) = 0;
  virtual void valueNull() = 0;

  // Disambiguation overloads: a bare string literal would otherwise prefer
  // the bool overload (const char * -> bool is a standard conversion;
  // const char * -> StringRef requires a user-defined conversion). Forwarding
  // explicitly to the StringRef overload keeps `OB.attribute("k","v")` and
  // `OB.value("x")` doing the obvious thing.
  void attribute(llvm::StringRef Key, const char *Value) {
    attribute(Key, llvm::StringRef(Value));
  }
  void value(const char *V) { value(llvm::StringRef(V)); }

  // Integer disambiguation: a plain `unsigned` (or `int`) argument would
  // otherwise be ambiguous between the int64_t and uint64_t overloads.
  // Route them to the signed path to match llvm::json::OStream's behavior
  // (it stores all integers as int64_t internally).
  void attribute(llvm::StringRef Key, int Value) {
    attribute(Key, static_cast<int64_t>(Value));
  }
  void attribute(llvm::StringRef Key, unsigned Value) {
    attribute(Key, static_cast<int64_t>(Value));
  }
  void value(int V) { value(static_cast<int64_t>(V)); }
  void value(unsigned V) { value(static_cast<int64_t>(V)); }

  virtual void flush() = 0;

  // ---- Convenience helpers, defined in terms of the primitives above ----

  template <typename Fn>
  void attributeObject(llvm::StringRef Key, Fn DoBody) {
    attributeBegin(Key);
    objectBegin();
    DoBody();
    objectEnd();
    attributeEnd();
  }

  template <typename Fn>
  void attributeArray(llvm::StringRef Key, Fn DoBody) {
    attributeBegin(Key);
    arrayBegin();
    DoBody();
    arrayEnd();
    attributeEnd();
  }

  // Like attributeArray but with the element count known up front, so CBOR
  // can emit a definite-length array. JSON behaviour is identical to
  // attributeArray.
  template <typename Fn>
  void attributeArrayN(llvm::StringRef Key, size_t N, Fn DoBody) {
    attributeBegin(Key);
    arrayBeginN(N);
    DoBody();
    arrayEnd();
    attributeEnd();
  }

  template <typename Fn> void object(Fn DoBody) {
    objectBegin();
    DoBody();
    objectEnd();
  }

  template <typename Fn> void array(Fn DoBody) {
    arrayBegin();
    DoBody();
    arrayEnd();
  }

  // Sparse-encoding helper used pervasively in JSONNodeDumper to skip
  // emitting boolean fields that are false. Promoted to the base class
  // so every backend benefits.
  void attributeOnlyIfTrue(llvm::StringRef Key, bool Value) {
    if (Value)
      attribute(Key, Value);
  }
};

// Generalized version of the deferred-array streaming logic that JSONNodeDumper
// inherits from today. Children are queued as lambdas so an "inner" array is
// only opened on the first child — preserving JSON-style streaming output and
// (when the backend is CBOR) the indefinite-length array property.
//
// Invariant mirrors the original NodeStreamer's: at any time the topmost
// pending lambda represents the *most recent* sibling at its nesting level;
// when a new sibling is added it is finalised with IsLastChild=false, when
// the parent closes any leftover lambdas are drained with IsLastChild=true.
class OutputStreamer {
public:
  // Where a streamer is in the tree it is writing: whether the current
  // parent has opened its array yet, whether anything has been written at
  // all, and the deferred sibling lambdas. Held apart from the streamer so
  // that several streamers can drive one node tree -- see the sharing
  // constructor below.
  struct StreamState {
    bool FirstChild = true;
    bool TopLevel = true;
    llvm::SmallVector<std::function<void(bool IsLastChild)>, 32> Pending;
  };

private:
  StreamState OwnState;
  StreamState &S;

protected:
  OutputBackend &OB;

public:
  // With ShareWith null the streamer owns its state, which is the ordinary
  // case. Passing another streamer makes the two write into the same node
  // tree: a child added through either one becomes a sibling of a child
  // added through the other. Used when one program is dumped from several
  // translation units, where each unit needs its own dumper (its own
  // SourceManager and printing policy) but the output is a single tree.
  explicit OutputStreamer(OutputBackend &Backend,
                          OutputStreamer *ShareWith = nullptr)
      : S(ShareWith ? ShareWith->S : OwnState), OB(Backend) {}

  template <typename Fn> void AddChild(Fn DoAddChild) {
    return AddChild("", DoAddChild);
  }

  template <typename Fn>
  void AddChild(llvm::StringRef Label, Fn DoAddChild) {
    if (S.TopLevel) {
      S.TopLevel = false;
      OB.objectBegin();
      DoAddChild();
      while (!S.Pending.empty()) {
        S.Pending.back()(true);
        S.Pending.pop_back();
      }
      OB.objectEnd();
      S.TopLevel = true;
      return;
    }

    std::string LabelStr = !Label.empty() ? Label.str() : "inner";
    bool WasFirstChild = S.FirstChild;
    auto DumpWithIndent = [=, this](bool IsLastChild) {
      if (WasFirstChild) {
        OB.attributeBegin(LabelStr);
        OB.arrayBegin();
      }

      S.FirstChild = true;
      unsigned Depth = S.Pending.size();
      OB.objectBegin();

      DoAddChild();

      while (Depth < S.Pending.size()) {
        S.Pending.back()(true);
        S.Pending.pop_back();
      }

      OB.objectEnd();

      if (IsLastChild) {
        OB.arrayEnd();
        OB.attributeEnd();
      }
    };

    if (S.FirstChild) {
      S.Pending.push_back(std::move(DumpWithIndent));
    } else {
      S.Pending.back()(false);
      S.Pending.back() = std::move(DumpWithIndent);
    }
    S.FirstChild = false;
  }

  template <typename Fn>
  void AddSingleChild(llvm::StringRef Label, Fn DoAddChild) {
    OB.attributeBegin(Label);
    bool SavedFirstChild = S.FirstChild;
    S.FirstChild = true;
    unsigned Depth = S.Pending.size();
    OB.objectBegin();

    DoAddChild();

    while (Depth < S.Pending.size()) {
      S.Pending.back()(true);
      S.Pending.pop_back();
    }

    OB.objectEnd();
    OB.attributeEnd();
    S.FirstChild = SavedFirstChild;
  }
};

} // inline namespace c2j_dumper
} // namespace clang

#endif // C_TO_JSON_OUTPUT_BACKEND_H
