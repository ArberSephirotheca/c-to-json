//===--- Library.cpp - c-to-json as a callable entry point ----------------===//

#include "Library.h"

#include "clang/Basic/Diagnostic.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Basic/Version.h"
#include "clang/Frontend/ASTUnit.h"
#include "clang/Tooling/ArgumentsAdjusters.h"
#include "clang/Tooling/CompilationDatabase.h"
#include "clang/Tooling/Tooling.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/raw_ostream.h"

#include "CborBackend.h"
#include "EventBackend.h"
#include "JSONNodeDumper.h"
#include "JsonBackend.h"
#include "OutputBackend.h"

#include <memory>
#include <utility>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define CTJ_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define CTJ_EXPORT
#endif

using namespace clang;
using namespace clang::tooling;

namespace ctj {

const char *const DefaultCudaIncludeDir = "/usr/share/c-to-json/include";

// Kept in step with the `cuda_flags` array in src/cu-to-json by
// tests/library/test_entry_point.py, which reads the wrapper's array out of
// the script and asserts the two produce the same bytes. There is no sharing
// the list itself: a shell reads one copy before the process starts, and a
// caller with no shell reaches the other.
std::vector<std::string> cudaFlags(llvm::StringRef IncludeDir) {
  std::string Dir = IncludeDir.str();
  return {
      "-x", "cuda",
      "-nocudainc",
      "-nocudalib",
      "-Wno-pragma-once-outside-header",
      "-Wno-register",
      "-I" + Dir,
      "-include", Dir + "/cuda.h",
      "-include", Dir + "/cuda_textures.h",
      "-include", Dir + "/cuda_curand.h",
  };
}

// Clang finds its own headers -- stddef.h, stdarg.h, the intrinsics -- in a
// resource directory it derives from the running executable's path. That
// derivation does not work under Emscripten: llvm::sys::fs::getMainExecutable
// picks its branch at compile time, Emscripten supplies dladdr, so the
// HAVE_DLOPEN branch wins. It calls dladdr(), ignores argv[0] entirely, and
// returns "" -- leaving the resource directory empty and every
// #include <stddef.h> unresolvable.
//
// argv[0] itself is fine: node hands over the real path of the .js, the
// browser build supplies one through Module.thisProgram, and a library call
// has no argv at all so run() passes the same conventional path. So do by
// hand what the driver would have done with it, and only when the result
// exists, so that an explicit -resource-dir still governs (ours is inserted
// first, and clang honours the last spelling).
std::string resourceDirFromArgv0(llvm::StringRef Argv0) {
  llvm::SmallString<128> Path(llvm::sys::path::parent_path(Argv0));
  llvm::sys::path::append(Path, "..", "lib", "clang",
                          std::to_string(CLANG_VERSION_MAJOR));
  llvm::sys::path::remove_dots(Path, /*remove_dot_dot=*/true);
  if (!llvm::sys::fs::is_directory(Path))
    return {};
  return std::string(Path);
}

namespace {

const char *levelName(DiagnosticsEngine::Level L) {
  switch (L) {
  case DiagnosticsEngine::Ignored:
    return "ignored";
  case DiagnosticsEngine::Note:
    return "note";
  case DiagnosticsEngine::Remark:
    return "remark";
  case DiagnosticsEngine::Warning:
    return "warning";
  case DiagnosticsEngine::Error:
    return "error";
  case DiagnosticsEngine::Fatal:
    return "fatal";
  }
  return "unknown";
}

// Where the CLI hands clang's own printer a stderr stream, a library caller
// wants the diagnostics back as data -- so this replaces the printer rather
// than wrapping it, and nothing reaches stderr.
class Collector : public DiagnosticConsumer {
  std::vector<Diagnostic> &Out;

public:
  explicit Collector(std::vector<Diagnostic> &Out) : Out(Out) {}

  void HandleDiagnostic(DiagnosticsEngine::Level Level,
                        const clang::Diagnostic &Info) override {
    // Keeps NumErrors/NumWarnings, which ToolInvocation consults.
    DiagnosticConsumer::HandleDiagnostic(Level, Info);

    Diagnostic D;
    D.Level = levelName(Level);
    llvm::SmallString<256> Message;
    Info.FormatDiagnostic(Message);
    D.Message = std::string(Message);
    if (Info.hasSourceManager() && Info.getLocation().isValid()) {
      PresumedLoc PL =
          Info.getSourceManager().getPresumedLoc(Info.getLocation());
      if (PL.isValid()) {
        D.File = PL.getFilename();
        D.Line = PL.getLine();
        D.Column = PL.getColumn();
      }
    }
    Out.push_back(std::move(D));
  }
};

void fail(Response &Res, std::string Message) {
  Diagnostic D;
  D.Level = "error";
  D.Message = std::move(Message);
  Res.Diagnostics.push_back(std::move(D));
  Res.Status = 1;
}

// ClangTool resolves a relative source path against the process working
// directory, which a caller passing bare text has no way to know. Anchoring
// every path at the virtual root makes the answer the same everywhere.
std::string anchor(llvm::StringRef Path) {
  if (llvm::sys::path::is_absolute(Path))
    return Path.str();
  return ("/" + Path).str();
}

// `auto` below: llvm::json returns Optional before LLVM 16, std::optional from it.
std::vector<std::string> stringList(const llvm::json::Object &O,
                                    llvm::StringRef Key) {
  std::vector<std::string> Out;
  if (const llvm::json::Array *A = O.getArray(Key))
    for (const llvm::json::Value &V : *A)
      if (auto S = V.getAsString())
        Out.push_back(S->str());
  return Out;
}

bool boolField(const llvm::json::Object &O, llvm::StringRef Key) {
  return O.getBoolean(Key).value_or(false);
}

std::string stringField(const llvm::json::Object &O, llvm::StringRef Key) {
  if (auto S = O.getString(Key))
    return S->str();
  return {};
}

} // namespace

bool parseRequest(llvm::StringRef Json, Request &Req,
                  std::vector<Diagnostic> &Diagnostics) {
  auto reject = [&](std::string Why) {
    Diagnostic D;
    D.Level = "error";
    D.Message = "malformed request: " + std::move(Why);
    Diagnostics.push_back(std::move(D));
    return false;
  };

  llvm::Expected<llvm::json::Value> Parsed = llvm::json::parse(Json);
  if (!Parsed)
    return reject(llvm::toString(Parsed.takeError()));
  const llvm::json::Object *Obj = Parsed->getAsObject();
  if (!Obj)
    return reject("expected a JSON object");

  if (const llvm::json::Array *Sources = Obj->getArray("sources")) {
    for (const llvm::json::Value &V : *Sources) {
      Source S;
      if (auto Text = V.getAsString()) {
        // A bare string is the text, with the path left to parse().
        S.Text = Text->str();
      } else if (const llvm::json::Object *SO = V.getAsObject()) {
        S.Path = stringField(*SO, "path");
        S.Text = stringField(*SO, "text");
      } else {
        continue;
      }
      Req.Sources.push_back(std::move(S));
    }
  }
  Req.Includes = stringList(*Obj, "includes");
  Req.Macros = stringList(*Obj, "macros");
  Req.ExtraArgs = stringList(*Obj, "args");
  Req.Cuda = boolField(*Obj, "cuda");
  Req.CudaIncludeDir = stringField(*Obj, "cudaIncludeDir");
  Req.PrintId = boolField(*Obj, "printId");
  Req.LaunchParams = boolField(*Obj, "launchParams");
  Req.InlineCtorFields = boolField(*Obj, "launchParamsInlineCtorFields");
  // "format": "json" | "cbor" | "events". `"cbor": true` is the older
  // spelling of "format": "cbor" and still works.
  const std::string Format = stringField(*Obj, "format");
  if (Format == "cbor")
    Req.Format = Request::Wire::Cbor;
  else if (Format == "events")
    Req.Format = Request::Wire::Events;
  else if (Format == "json" || Format.empty())
    Req.Format = boolField(*Obj, "cbor") ? Request::Wire::Cbor
                                         : Request::Wire::Json;
  else
    return reject("unknown format '" + Format + "'");
  return true;
}

std::vector<ASTContext *> Program::contexts() const {
  std::vector<ASTContext *> Out;
  Out.reserve(Units.size());
  for (const auto &AST : Units)
    Out.push_back(&AST->getASTContext());
  return Out;
}

Program parse(const Request &Req, std::vector<Diagnostic> &Diagnostics) {
  Program P;

  // Layered so that a later spelling wins: the CUDA stubs are the defaults
  // this file owns, then the caller's include paths and macros, then
  // whatever it wants to say to clang directly.
  std::vector<std::string> Args;
  if (Req.Cuda) {
    const std::string Dir = Req.CudaIncludeDir.empty()
                                ? std::string(DefaultCudaIncludeDir)
                                : Req.CudaIncludeDir;
    std::vector<std::string> Cuda = cudaFlags(Dir);
    Args.insert(Args.end(), Cuda.begin(), Cuda.end());
  }
  for (const std::string &I : Req.Includes)
    Args.push_back("-I" + I);
  for (const std::string &M : Req.Macros)
    Args.push_back("-D" + M);
  Args.insert(Args.end(), Req.ExtraArgs.begin(), Req.ExtraArgs.end());

  FixedCompilationDatabase Compilations("/", Args);

#ifdef __EMSCRIPTEN__
  // No argv here, so name the path the browser build claims for itself
  // (src/wasm-pre.js sets the same one), which is where the resource headers
  // are preloaded.
  const std::string ResourceDir = resourceDirFromArgv0("/usr/bin/c-to-json");
#endif

  Collector DiagCollector(Diagnostics);

  for (size_t I = 0; I < Req.Sources.size(); ++I) {
    const Source &S = Req.Sources[I];
    std::string Path = S.Path.empty()
                           ? ("/source" + std::to_string(I) +
                              (Req.Cuda ? ".cu" : ".c"))
                           : anchor(S.Path);

    ClangTool Tool(Compilations, {Path});
    Tool.setDiagnosticConsumer(&DiagCollector);
    // The text never touches a filesystem: it is overlaid in memory at the
    // path above, which is also the path the dump and any diagnostic report.
    Tool.mapVirtualFile(Path, S.Text);
#ifdef __EMSCRIPTEN__
    if (!ResourceDir.empty())
      Tool.appendArgumentsAdjuster(getInsertArgumentAdjuster(
          ("-resource-dir=" + ResourceDir).c_str(),
          ArgumentInsertPosition::BEGIN));
#endif

    std::vector<std::unique_ptr<ASTUnit>> Built;
    if (int R = Tool.buildASTs(Built))
      P.Status = R;
    for (auto &AST : Built) {
      // buildASTs only reports whether a unit could be constructed at all: a
      // source that failed to compile still yields an ASTUnit, so on its own
      // it would turn a fatal error into success.
      if (AST->getDiagnostics().hasErrorOccurred())
        P.Status = 1;
      P.Units.push_back(std::move(AST));
    }
  }
  return P;
}

void dump(const Program &P, const Request &Req, clang::OutputBackend &OB) {
  SerializationOptions Opts;
  Opts.PrintId = Req.PrintId;
  Opts.LaunchParams = Req.LaunchParams;
  Opts.InlineCtorFields = Req.InlineCtorFields;

  JSONDumper::dumpProgram(OB, P.contexts(), Opts);
  OB.flush();
}

Response run(const Request &Req) {
  Response Res;
  if (Req.Sources.empty()) {
    fail(Res, "no source given");
    return Res;
  }

  Program P = parse(Req, Res.Diagnostics);
  Res.Status = P.Status;
  if (P.empty()) {
    fail(Res, "no input could be parsed");
    return Res;
  }

  llvm::raw_string_ostream Out(Res.Data);
  std::unique_ptr<OutputBackend> Backend;
  switch (Req.Format) {
  case Request::Wire::Cbor:
    Backend = std::make_unique<CborBackend>(Out);
    break;
  case Request::Wire::Events:
    Backend = std::make_unique<EventBackend>(Out);
    break;
  case Request::Wire::Json:
    Backend = std::make_unique<JsonBackend>(Out);
    break;
  }

  dump(P, Req, *Backend);
  Out.flush();
  return Res;
}

} // namespace ctj

//===----------------------------------------------------------------------===//
// C entry points
//
// A C ABI rather than embind: the request is small enough to pass as JSON
// text, the response is not (a five-line kernel dumps 6MB), and quoting six
// megabytes into a JSON string to hand it back would cost more than the parse
// that produced it. So the payload leaves as raw bytes and only the status
// and the diagnostics are encoded.
//===----------------------------------------------------------------------===//

namespace {

std::string diagnosticsJson(const std::vector<ctj::Diagnostic> &Diags) {
  llvm::json::Array Arr;
  for (const ctj::Diagnostic &D : Diags) {
    llvm::json::Object O{{"level", D.Level}, {"message", D.Message}};
    if (!D.File.empty()) {
      O["file"] = D.File;
      O["line"] = static_cast<int64_t>(D.Line);
      O["column"] = static_cast<int64_t>(D.Column);
    }
    Arr.push_back(std::move(O));
  }
  std::string S;
  llvm::raw_string_ostream OS(S);
  OS << llvm::json::Value(std::move(Arr));
  OS.flush();
  return S;
}

} // namespace

// Opaque to the caller; it holds the payload alive until ctj_result_free.
struct ctj_result {
  int Status = 0;
  std::string Data;
  std::string Diagnostics;
};

extern "C" {

CTJ_EXPORT ctj_result *ctj_run(const char *RequestJson) {
  auto *Result = new (std::nothrow) ctj_result();
  if (!Result)
    return nullptr;

  std::vector<ctj::Diagnostic> Diags;
  ctj::Request Req;
  if (!ctj::parseRequest(RequestJson ? RequestJson : "", Req, Diags)) {
    Result->Status = 2;
    Result->Diagnostics = diagnosticsJson(Diags);
    return Result;
  }

  ctj::Response Res = ctj::run(Req);
  Result->Status = Res.Status;
  Result->Data = std::move(Res.Data);
  Result->Diagnostics = diagnosticsJson(Res.Diagnostics);
  return Result;
}

CTJ_EXPORT int ctj_result_status(const ctj_result *R) {
  return R ? R->Status : 1;
}

CTJ_EXPORT const char *ctj_result_data(const ctj_result *R) {
  return R ? R->Data.data() : nullptr;
}

CTJ_EXPORT size_t ctj_result_size(const ctj_result *R) {
  return R ? R->Data.size() : 0;
}

CTJ_EXPORT const char *ctj_result_diagnostics(const ctj_result *R) {
  return R ? R->Diagnostics.c_str() : nullptr;
}

CTJ_EXPORT void ctj_result_free(ctj_result *R) { delete R; }

} // extern "C"
