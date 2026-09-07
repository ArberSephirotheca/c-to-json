//===--- Library.h - c-to-json as a callable entry point ------------------===//
//
// `main` is a command line: it takes paths, reads a compilation database,
// writes to a file and reports failure as an exit status. None of that
// survives a browser, where there is no filesystem, no process and no
// stderr worth reading. This header is the same tool addressed as a
// function -- source text in, bytes and diagnostics out.
//
// It is deliberately independent of `llvm::cl`. `CommonOptionsParser` writes
// into a process-global option registry, which is defensible for a program
// invoked once and fatal for a module a page calls repeatedly; a
// `FixedCompilationDatabase` built per call has no such state.
//
//===----------------------------------------------------------------------===//

#ifndef C_TO_JSON_LIBRARY_H
#define C_TO_JSON_LIBRARY_H

#include "OutputBackend.h"

#include "clang/Frontend/ASTUnit.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"

#include <memory>
#include <string>
#include <vector>

namespace ctj {

// One translation unit, supplied as text. Path is what the dump reports as
// `loc.file` and what a diagnostic names, so it is worth passing something
// the caller recognises; a relative path is anchored at the virtual root.
struct Source {
  std::string Path;
  std::string Text;
};

struct Request {
  std::vector<Source> Sources;
  // Spelled without their flags: "foo/bar", not "-Ifoo/bar".
  std::vector<std::string> Includes;
  std::vector<std::string> Macros;
  // Passed to clang verbatim, after everything above, so a caller can
  // override any default this file chose.
  std::vector<std::string> ExtraArgs;

  // Compile as CUDA, with the bundled stub headers. See cudaFlags().
  bool Cuda = false;
  // Where those stubs live. Empty means DefaultCudaIncludeDir.
  std::string CudaIncludeDir;

  bool PrintId = false;
  bool LaunchParams = false;
  bool InlineCtorFields = false;

  // Which of the three backends writes the dump. All three say the same
  // thing; they differ in what it costs to produce and to read back.
  //
  //   Json    text, and what every existing consumer reads
  //   Cbor    RFC 8949, ~15% smaller and much cheaper to write than text
  //   Events  a flat tag stream (EventBackend.h) a consumer turns into an
  //           object graph in one pass -- cheapest of the three end to end
  //           where the consumer wants a graph rather than bytes
  enum class Wire { Json, Cbor, Events };
  Wire Format = Wire::Json;
};

struct Diagnostic {
  // "ignored", "note", "remark", "warning", "error" or "fatal".
  std::string Level;
  std::string Message;
  // Empty/zero when the diagnostic has no source location -- a driver
  // complaint about an unknown flag, say.
  std::string File;
  unsigned Line = 0;
  unsigned Column = 0;
};

struct Response {
  // 0 on success. Non-zero if any unit failed to build or produced an error
  // diagnostic -- the same contract `main` returns, so a caller that only
  // looks at this reads failure exactly as the CLI does.
  int Status = 0;
  // The dump. Empty when Status is non-zero and nothing could be parsed.
  std::string Data;
  std::vector<Diagnostic> Diagnostics;
};

// The CUDA stub flags, in the order `cu-to-json` passes them. This is the
// copy that owns them for anything that is not a shell: a wasm caller asks
// for Request::Cuda instead of transcribing the list.
std::vector<std::string> cudaFlags(llvm::StringRef IncludeDir);

// Where `make install` puts dist-include under a /usr prefix, which is also
// where the web build preloads it into MEMFS. A native caller installed
// elsewhere must set Request::CudaIncludeDir.
extern const char *const DefaultCudaIncludeDir;

// Every translation unit of one call, parsed and held together.
//
// They are held rather than consumed because the dump needs them all alive at
// once: the ids emitted under PrintId are node addresses, unique only while
// the contexts they were allocated from are live, so a unit freed early could
// hand out an address a later unit reuses and a call site would resolve,
// silently, to the wrong declaration.
struct Program {
  std::vector<std::unique_ptr<clang::ASTUnit>> Units;
  // Non-zero if a unit failed to build or produced an error diagnostic --
  // the status the CLI would have exited with.
  int Status = 0;

  bool empty() const { return Units.empty(); }
  std::vector<clang::ASTContext *> contexts() const;
};

// Read a Request out of the JSON a caller sends. Returns false, with an
// explanation appended to Diagnostics, when the text is not an object.
// Unknown members are ignored; every member is optional.
bool parseRequest(llvm::StringRef Json, Request &Req,
                  std::vector<Diagnostic> &Diagnostics);

// Parse every source. Diagnostics are appended, not replaced.
Program parse(const Request &Req, std::vector<Diagnostic> &Diagnostics);

// Write one program through any backend. Split from run() so that a caller
// with a backend of its own -- the wasm build hands the walk to a JS object
// graph rather than to bytes -- does not have to reimplement the parse.
void dump(const Program &P, const Request &Req, clang::OutputBackend &OB);

// Both of the above, with the bytes collected into a string. Never calls
// exit(); a bad request comes back as a Response with a diagnostic in it.
Response run(const Request &Req);

// Clang derives its resource directory -- stddef.h and friends -- from
// argv[0], and under Emscripten the derivation it would do for itself
// returns nothing (see the comment at the definition). Returns "" when the
// directory implied by Argv0 does not exist, in which case the caller should
// leave the command line alone and let clang decide.
std::string resourceDirFromArgv0(llvm::StringRef Argv0);

} // namespace ctj

#endif // C_TO_JSON_LIBRARY_H
