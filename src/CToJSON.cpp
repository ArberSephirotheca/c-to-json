#include <memory>
#include <sstream>
#include <iostream>

#include "llvm/Support/Error.h"
#include "llvm/Support/raw_os_ostream.h"
#include "llvm/Support/ToolOutputFile.h"
#include "llvm/Support/WithColor.h"

// Declares clang::ASTUnit -- one input, parsed and retained.
#include "clang/Frontend/ASTUnit.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/Tooling.h"
// Declares llvm::cl::extrahelp.
#include "llvm/Support/CommandLine.h"

#ifdef __EMSCRIPTEN__
#include "clang/Basic/Version.h"
#include "clang/Tooling/ArgumentsAdjusters.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"
#endif

#include "CborBackend.h"
#include "JSONNodeDumper.h"
#include "JsonBackend.h"
#include "OutputBackend.h"

using namespace clang::tooling;
using namespace llvm;
using namespace clang;

// Apply a custom category to all command-line options so that they are the
// only ones displayed.
static llvm::cl::OptionCategory AppCategory("c-to-json options");

// CommonOptionsParser declares HelpMessage with a description of the common
// command-line options related to the compilation database and input files.
// It's nice to have this help message in all tools.
static cl::extrahelp CommonHelp(CommonOptionsParser::HelpMessage);

// A help message for this specific tool can be added afterwards.
static cl::extrahelp MoreHelp("\nGenerates a JSON representation of the C source file.\n");

static cl::opt<bool> PrintId("print-id", cl::desc("Print object runtime identifiers."),
                             cl::init(false),
                             cl::cat(AppCategory));

static cl::opt<bool> LaunchParams(
    "launch-params",
    cl::desc("Run CUDA kernel-launch analysis and emit LaunchParam entries."),
    cl::init(false),
    cl::cat(AppCategory));

static cl::opt<bool> InlineCtorFields(
    "launch-params-inline-ctor-fields",
    cl::desc("Resolve `obj.field` launch-arg / dim expressions through the "
             "struct's ctor member-init-list. Improves precision for "
             "Range-style helpers but can slow downstream SMT tooling on "
             "kernels where the resolved fields fan out into large "
             "address expressions."),
    cl::init(false),
    cl::cat(AppCategory));

static cl::opt<bool> EmitCbor(
    "cbor",
    cl::desc("Emit CBOR (RFC 8949) instead of JSON. Pipe through "
             "`cbordump -j` to decode for inspection."),
    cl::init(false),
    cl::cat(AppCategory));

// Output filename option
static cl::opt<std::string> OutputFileName(
    "o", cl::init("-"),
    cl::desc("Output AST in a JSON format to the given file name or '-' for stdout."),
    cl::value_desc("filename"),
    cl::cat(AppCategory));

static void error(Twine Message) {
  WithColor::error() << Message << '\n';
  exit(1);
}

#ifdef __EMSCRIPTEN__
// Clang finds its own headers -- stddef.h, stdarg.h, the intrinsics -- in a
// resource directory it derives from the running executable's path. That
// derivation does not work under Emscripten: llvm::sys::fs::getMainExecutable
// picks its branch at compile time, Emscripten supplies dladdr, so the
// HAVE_DLOPEN branch wins. It calls dladdr(), ignores argv[0] entirely, and
// returns "" here -- leaving the resource directory empty and every
// #include <stddef.h> unresolvable.
//
// argv[0] itself is fine: node hands over the real path of the .js, and the
// browser build supplies one through Module.thisProgram. So do by hand what
// the driver would have done with it, and only when the result exists, so
// that an explicit -resource-dir on the command line still governs (ours is
// inserted first, and clang honours the last spelling).
static std::string resourceDirFromArgv0(const char *Argv0) {
  SmallString<128> Path(sys::path::parent_path(Argv0));
  sys::path::append(Path, "..", "lib", "clang",
                    std::to_string(CLANG_VERSION_MAJOR));
  sys::path::remove_dots(Path, /*remove_dot_dot=*/true);
  if (!sys::fs::is_directory(Path))
    return {};
  return std::string(Path);
}
#endif

int main(int argc, const char **argv) {
  auto ParserErr = CommonOptionsParser::create(argc, argv, AppCategory);
  if (!ParserErr)
    // Without this, a rejected command line fell through to the end of main()
    // and implicitly returned 0, so an unknown flag produced exit 0, an empty
    // stdout and (because create() reports through the Error rather than
    // printing) no diagnostic at all.
    error(llvm::toString(ParserErr.takeError()));

  // An empty source path list needs no check of its own: create() declares
  // the positional list cl::OneOrMore, so it is already rejected above.
  auto &OptionsParser = *ParserErr;

  // Every input is parsed by this one process, and every AST stays alive until
  // the whole program has been written -- hence buildASTs rather than run(),
  // which tears each unit down before starting the next. The ids emitted under
  // --print-id are node addresses, and a consumer uses them to tie a call site
  // to the declaration it references. Addresses are only unique while the
  // contexts they were allocated from are all live, so a unit freed early (or
  // parsed by a second process) could hand out an address a later unit reuses,
  // and the call would resolve, silently, to the wrong declaration.
  //
  // One ClangTool per source rather than one over the whole list, because
  // ClangTool::run announces "[N/M] Processing file ..." on stderr whenever it
  // is given more than one file. The output is consumed by faial-drf, which
  // wants diagnostics on stderr and nothing else, and ClangTool exposes no
  // switch for that line (setPrintErrorMessage governs only the "Error while
  // processing" message). A tool holding a single path never reaches it. The
  // units still all end up in one vector, alive together, so the id argument
  // above is unaffected.
  int Result = 0;
  std::vector<std::unique_ptr<ASTUnit>> ASTs;
#ifdef __EMSCRIPTEN__
  const std::string ResourceDir = resourceDirFromArgv0(argv[0]);
#endif
  for (const std::string &Source : OptionsParser.getSourcePathList()) {
    ClangTool Tool(OptionsParser.getCompilations(), {Source});
#ifdef __EMSCRIPTEN__
    if (!ResourceDir.empty())
      Tool.appendArgumentsAdjuster(getInsertArgumentAdjuster(
          ("-resource-dir=" + ResourceDir).c_str(),
          ArgumentInsertPosition::BEGIN));
#endif
    std::vector<std::unique_ptr<ASTUnit>> Built;
    if (int R = Tool.buildASTs(Built))
      Result = R;
    for (auto &AST : Built)
      ASTs.push_back(std::move(AST));
  }

  std::vector<ASTContext *> Units;
  Units.reserve(ASTs.size());
  for (const auto &AST : ASTs) {
    // buildASTs only reports whether a unit could be constructed at all: a
    // source that failed to compile still yields an ASTUnit, so on its own it
    // would turn a fatal error into exit 0. run() failed the invocation on any
    // diagnostic error, and that contract is what stops a batch harness
    // reading a broken file as an empty one, so re-impose it here.
    if (AST->getDiagnostics().hasErrorOccurred())
      Result = 1;
    Units.push_back(&AST->getASTContext());
  }

  if (Units.empty()) {
    WithColor::error() << "no input file could be parsed\n";
    // buildASTs already returns non-zero here; the fallback covers the case
    // where it somehow reported success with nothing built.
    return Result ? Result : 1;
  }

  std::error_code EC;
  // CBOR is binary; use OF_None so raw bytes pass through (Windows would
  // otherwise mangle 0x0A).
  auto OpenFlags =
      EmitCbor.getValue() ? llvm::sys::fs::OF_None : llvm::sys::fs::OF_Text;
  llvm::ToolOutputFile Out(OutputFileName, EC, OpenFlags);
  if (EC)
      error(EC.message());

  std::unique_ptr<OutputBackend> Backend;
  if (EmitCbor.getValue())
    Backend = std::make_unique<CborBackend>(Out.os());
  else
    Backend = std::make_unique<JsonBackend>(Out.os());

  SerializationOptions Opts;
  Opts.PrintId = PrintId.getValue();
  Opts.LaunchParams = LaunchParams.getValue();
  Opts.InlineCtorFields = InlineCtorFields.getValue();

  JSONDumper::dumpProgram(*Backend, Units, Opts);
  Backend->flush();

  Out.keep();
  return Result;
}
