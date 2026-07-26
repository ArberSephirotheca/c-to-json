#include <memory>
#include <sstream>
#include <iostream>

#include "llvm/Support/Error.h"
#include "llvm/Support/raw_os_ostream.h"
#include "llvm/Support/ToolOutputFile.h"
#include "llvm/Support/WithColor.h"

// Declares clang::SyntaxOnlyAction.
#include "clang/Frontend/FrontendActions.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/Tooling.h"
// Declares llvm::cl::extrahelp.
#include "llvm/Support/CommandLine.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/AST/RecursiveASTVisitor.h"

#include "CborBackend.h"
#include "JSONNodeDumper.h"
#include "JsonBackend.h"
#include "OutputBackend.h"
#include "clang/AST/ASTConsumer.h"

using namespace clang::tooling;
using namespace llvm;
using namespace clang;
using namespace clang::ast_matchers;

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

class JSONPrinter : public ASTConsumer,
                public RecursiveASTVisitor<JSONPrinter> {
  typedef RecursiveASTVisitor<JSONPrinter> base;

public:
  JSONPrinter(OutputBackend &OB)
      : OB(OB)
      {}

  void HandleTranslationUnit(ASTContext &Context) override {
    TranslationUnitDecl *D = Context.getTranslationUnitDecl();
    if (D) {
      auto &Context = D->getASTContext();
      SerializationOptions Opts;
      Opts.PrintId = PrintId.getValue();
      Opts.LaunchParams = LaunchParams.getValue();
      Opts.InlineCtorFields = InlineCtorFields.getValue();
      JSONDumper P(OB, Context, Opts);
      P.Visit(D);
      OB.flush();
    } else {
      base::TraverseDecl(D);
    }
  }

private:
  OutputBackend &OB;
};

struct PrinterFactory {

  PrinterFactory(OutputBackend &OB) : OB(OB)
    {}

  std::unique_ptr<clang::ASTConsumer> newASTConsumer() {
#if LLVM_VERSION_MAJOR <= 9
    return llvm::make_unique<JSONPrinter>(OB);
#else
    return std::make_unique<JSONPrinter>(OB);
#endif
  }

  private:

  OutputBackend &OB;
};

static void error(Twine Message) {
  WithColor::error() << Message << '\n';
  exit(1);
}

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

  ClangTool Tool(OptionsParser.getCompilations(),
                  OptionsParser.getSourcePathList());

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

  PrinterFactory ac(*Backend);
  auto result = Tool.run(newFrontendActionFactory(&ac).get());

  Out.keep();
  return result;
}
