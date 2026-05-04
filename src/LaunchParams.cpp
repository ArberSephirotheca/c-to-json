//===--- LaunchParams.cpp - cu-launch-params CLI -------------------------===//
//
// CLI driver for the cu-launch-params binary. Walks a TU via the shared
// analysis library (LaunchAnalysis.h), then emits one JSON envelope per
// launch site in the v1 schema (string-form expressions + const-folded
// integer values per axis).
//
// See launch-params.md for the schema.
//
//===----------------------------------------------------------------------===//

#include <memory>
#include <string>
#include <vector>

#include "llvm/Support/CommandLine.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/ToolOutputFile.h"
#include "llvm/Support/WithColor.h"
#include "llvm/Support/raw_ostream.h"

#include "clang/AST/ASTConsumer.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/PrettyPrinter.h"
#include "clang/AST/TemplateBase.h"
#include "clang/Basic/SourceLocation.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Frontend/FrontendActions.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/Tooling.h"

#include "LaunchAnalysis.h"

using namespace clang;
using namespace clang::tooling;
using namespace llvm;

static cl::OptionCategory AppCategory("cu-launch-params options");
static cl::extrahelp CommonHelp(CommonOptionsParser::HelpMessage);
static cl::extrahelp MoreHelp(
    "\nExtracts CUDA kernel-launch parameters from a translation unit.\n");

static cl::opt<std::string> OutputFileName(
    "o", cl::init("-"),
    cl::desc("Output JSON to the given file name or '-' for stdout."),
    cl::value_desc("filename"), cl::cat(AppCategory));

namespace {

// ---------------------------------------------------------------------------
// JSON-string emission helpers (v1 shape)
// ---------------------------------------------------------------------------

// Collapse internal whitespace runs to single spaces and trim ends.
static std::string normalizeWhitespace(StringRef Text) {
  std::string Out;
  Out.reserve(Text.size());
  bool InSpace = true;
  for (char C : Text) {
    if (C == '\n' || C == '\r' || C == '\t' || C == ' ') {
      if (!InSpace) {
        Out.push_back(' ');
        InSpace = true;
      }
    } else {
      Out.push_back(C);
      InSpace = false;
    }
  }
  while (!Out.empty() && Out.back() == ' ')
    Out.pop_back();
  return Out;
}

// Pretty-print an expression to a single normalised line.
static std::string getExprText(const Expr *E, const SourceManager &,
                               const LangOptions &LO) {
  if (!E)
    return "";
  std::string S;
  raw_string_ostream OS(S);
  PrintingPolicy PP{LO};
  PP.SuppressTagKeyword = true;
  PP.SuppressScope = false;
  E->printPretty(OS, nullptr, PP);
  OS.flush();
  return normalizeWhitespace(S);
}

static void setIntValue(json::Object &O, const Expr *E,
                        const ASTContext &Ctx) {
  const Expr *Ev = E ? E->IgnoreImpCasts() : nullptr;
  Expr::EvalResult ER;
  if (Ev && Ev->EvaluateAsInt(ER, Ctx) && ER.Val.isInt()) {
    APSInt I = ER.Val.getInt();
    if (I.isSigned() && I.isSignedIntN(64))
      O["value"] = I.getSExtValue();
    else if (!I.isSigned() && I.isIntN(63))
      O["value"] = static_cast<int64_t>(I.getZExtValue());
    else
      O["value"] = nullptr;
  } else {
    O["value"] = nullptr;
  }
}

static json::Object makeScalar(const Expr *E, const ASTContext &Ctx) {
  json::Object O;
  if (!E) {
    O["expr"] = "";
    O["value"] = nullptr;
    return O;
  }
  const Expr *Inner = E;
  if (const auto *DAE = dyn_cast<CXXDefaultArgExpr>(E))
    Inner = DAE->getExpr();
  O["expr"] = getExprText(Inner, Ctx.getSourceManager(), Ctx.getLangOpts());
  setIntValue(O, Inner, Ctx);
  return O;
}

static json::Object defaultOne() {
  json::Object O;
  O["expr"] = "1";
  O["value"] = 1;
  return O;
}

static json::Object defaultZero() {
  json::Object O;
  O["expr"] = "0";
  O["value"] = 0;
  return O;
}

static json::Object makeSymbolicAxis(StringRef VarName, StringRef Axis) {
  json::Object O;
  O["expr"] = (VarName + "." + Axis).str();
  O["value"] = nullptr;
  return O;
}

// Project a Dim3Axes (from analysis) into the {x, y, z}-of-{expr,value}
// shape. When Resolved is false, fall back to scalar treatment.
static json::Object emitDim3Object(const cuda_launch::Dim3Axes &A,
                                   const Expr *FallbackE,
                                   const ASTContext &Ctx) {
  json::Object Out;
  if (!A.Resolved) {
    Out["x"] = makeScalar(FallbackE, Ctx);
    Out["y"] = defaultOne();
    Out["z"] = defaultOne();
    return Out;
  }
  auto axis = [&](const Expr *AxE, StringRef Name) -> json::Object {
    if (AxE)
      return makeScalar(AxE, Ctx);
    if (A.Escaped && !A.VarName.empty())
      return makeSymbolicAxis(A.VarName, Name);
    return defaultOne();
  };
  Out["x"] = axis(A.X, "x");
  Out["y"] = axis(A.Y, "y");
  Out["z"] = axis(A.Z, "z");
  return Out;
}

static json::Array makeArgs(const FunctionDecl *Kernel,
                            ArrayRef<const Expr *> CallArgs,
                            const ASTContext &Ctx) {
  json::Array Out;
  unsigned NumParams = Kernel ? Kernel->getNumParams() : 0;
  for (unsigned I = 0, N = CallArgs.size(); I < N; ++I) {
    json::Object A;
    A["position"] = static_cast<int64_t>(I);
    if (Kernel && I < NumParams)
      A["param_name"] = Kernel->getParamDecl(I)->getNameAsString();
    else
      A["param_name"] = "";
    const Expr *E = CallArgs[I];
    A["expr"] = E ? getExprText(E, Ctx.getSourceManager(), Ctx.getLangOpts())
                  : "";
    if (E && !E->getType()->isPointerType())
      setIntValue(A, E, Ctx);
    Out.push_back(std::move(A));
  }
  return Out;
}

static json::Object makeLocation(SourceLocation Loc, const SourceManager &SM) {
  json::Object O;
  PresumedLoc PL = SM.getPresumedLoc(SM.getExpansionLoc(Loc));
  if (PL.isValid()) {
    O["file"] = std::string(PL.getFilename());
    O["line"] = static_cast<int64_t>(PL.getLine());
    O["col"] = static_cast<int64_t>(PL.getColumn());
  } else {
    O["file"] = "";
    O["line"] = nullptr;
    O["col"] = nullptr;
  }
  return O;
}

static void writeKernelName(const FunctionDecl *FD, json::Object &Out) {
  if (!FD) {
    Out["kernel"] = "";
    Out["kernel_qualified"] = "";
    Out["template_args"] = json::Array{};
    return;
  }
  Out["kernel"] = FD->getNameAsString();
  Out["kernel_qualified"] = FD->getQualifiedNameAsString();

  json::Array TArgs;
  if (const TemplateArgumentList *TAL = FD->getTemplateSpecializationArgs()) {
    PrintingPolicy PP{FD->getASTContext().getLangOpts()};
    PP.SuppressTagKeyword = true;
    for (unsigned I = 0, N = TAL->size(); I < N; ++I) {
      std::string S;
      raw_string_ostream OS(S);
      TAL->get(I).print(PP, OS, /*IncludeType=*/true);
      OS.flush();
      TArgs.push_back(normalizeWhitespace(S));
    }
  }
  Out["template_args"] = std::move(TArgs);
}

// ---------------------------------------------------------------------------
// Driver
// ---------------------------------------------------------------------------

static json::Object emitLaunch(const cuda_launch::LaunchRecord &R,
                               ASTContext &Ctx) {
  json::Object Entry;
  writeKernelName(R.Kernel, Entry);
  Entry["location"] = makeLocation(R.Loc, Ctx.getSourceManager());
  Entry["host_function"] =
      R.HostFunction ? R.HostFunction->getQualifiedNameAsString() : std::string();

  if (R.LaunchForm == cuda_launch::LaunchRecord::Form::RuntimeAPI)
    Entry["launch_api"] = R.LaunchAPI;

  Entry["grid"] = emitDim3Object(R.Grid, /*FallbackE=*/nullptr, Ctx);
  Entry["block"] = emitDim3Object(R.Block, /*FallbackE=*/nullptr, Ctx);
  Entry["shared_mem"] = R.SharedMem ? makeScalar(R.SharedMem, Ctx)
                                    : defaultZero();
  Entry["stream"] = R.Stream ? makeScalar(R.Stream, Ctx) : defaultZero();

  if (R.LaunchForm == cuda_launch::LaunchRecord::Form::RuntimeAPI) {
    Entry["args"] = json::Array{};
    Entry["notes"] = "cudaLaunchKernel: kernel-arg aggregate not inspected";
  } else {
    Entry["args"] = makeArgs(R.Kernel, R.Args, Ctx);
  }

  return Entry;
}

static json::Object emitWarning(const cuda_launch::LaunchWarning &W,
                                const SourceManager &SM) {
  json::Object Obj;
  Obj["location"] = makeLocation(W.Loc, SM);
  if (!W.API.empty()) {
    Obj["kind"] = "unresolved_launch_target";
    Obj["api"] = W.API;
  } else {
    Obj["kind"] = "unresolved_kernel_callee";
    Obj["host_function"] =
        W.HostFunction ? W.HostFunction->getQualifiedNameAsString()
                       : std::string();
  }
  return Obj;
}

class LaunchConsumer : public ASTConsumer {
public:
  LaunchConsumer(raw_ostream &Out) : Out(Out) {}

  void HandleTranslationUnit(ASTContext &Ctx) override {
    cuda_launch::LaunchAnalysisResult Result =
        cuda_launch::analyzeLaunches(Ctx);

    json::Array Launches;
    Launches.reserve(Result.Launches.size());
    for (const auto &R : Result.Launches)
      Launches.push_back(emitLaunch(R, Ctx));

    json::Array Warnings;
    Warnings.reserve(Result.Warnings.size());
    const SourceManager &SM = Ctx.getSourceManager();
    for (const auto &W : Result.Warnings)
      Warnings.push_back(emitWarning(W, SM));

    json::Object Doc;
    Doc["schema_version"] = 1;
    if (auto FE = SM.getFileEntryRefForID(SM.getMainFileID()))
      Doc["tu"] = FE->getName().str();
    else
      Doc["tu"] = "";
    Doc["launches"] = std::move(Launches);
    if (!Warnings.empty())
      Doc["warnings"] = std::move(Warnings);

    Out << json::Value(std::move(Doc)) << "\n";
  }

private:
  raw_ostream &Out;
};

struct ConsumerFactory {
  ConsumerFactory(raw_ostream &Out) : Out(Out) {}

  std::unique_ptr<ASTConsumer> newASTConsumer() {
    return std::make_unique<LaunchConsumer>(Out);
  }

private:
  raw_ostream &Out;
};

static void error(Twine Message) {
  WithColor::error() << Message << '\n';
  exit(1);
}

} // namespace

int main(int argc, const char **argv) {
  auto ExpectedParser = CommonOptionsParser::create(argc, argv, AppCategory);
  if (!ExpectedParser) {
    WithColor::error() << toString(ExpectedParser.takeError()) << '\n';
    return 1;
  }
  CommonOptionsParser &OptionsParser = *ExpectedParser;
  ClangTool Tool(OptionsParser.getCompilations(),
                 OptionsParser.getSourcePathList());

  std::error_code EC;
  ToolOutputFile Out(OutputFileName, EC, sys::fs::OF_Text);
  if (EC)
    error(EC.message());

  ConsumerFactory CF(Out.os());
  int Result = Tool.run(newFrontendActionFactory(&CF).get());
  Out.keep();
  return Result;
}
