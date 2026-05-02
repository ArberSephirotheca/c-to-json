//===--- LaunchParams.cpp - CUDA kernel-launch parameter extractor -------===//
//
// Walks a translation unit and emits a JSON envelope describing every CUDA
// kernel launch site it can find: <<<grid, block, sharedMem, stream>>> calls,
// plus runtime-API launches via cudaLaunchKernel / cudaLaunchCooperativeKernel.
//
// See launch-params.md for the schema and design notes.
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
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/PrettyPrinter.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/TemplateBase.h"
#include "clang/Basic/SourceLocation.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Frontend/FrontendActions.h"
#include "clang/Lex/Lexer.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/Tooling.h"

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
// Helpers
// ---------------------------------------------------------------------------

// Collapse internal whitespace runs to single spaces and trim ends.
static std::string normalizeWhitespace(StringRef Text) {
  std::string Out;
  Out.reserve(Text.size());
  bool InSpace = true; // skip leading whitespace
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

// Pretty-print an expression to a single normalized line. Pretty-printing
// expands macros (so `#define B 256; B` prints as `256`) and gives us the
// post-substitution textual form the spec asks for. Default-arg expressions
// pretty-print as their default value (e.g. `1` for dim3's defaults).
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

// Set O["value"] from an integer-evaluable Expr; null if not constant.
static void setIntValue(json::Object &O, const Expr *E,
                        const ASTContext &Ctx) {
  // Peel implicit casts so a literal 0 cast to e.g. cudaStream_t still
  // evaluates as 0.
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

// {"expr": <text>, "value": <int|null>} object for a dim/scalar expression.
static json::Object makeScalar(const Expr *E, const ASTContext &Ctx) {
  json::Object O;
  if (!E) {
    O["expr"] = "";
    O["value"] = nullptr;
    return O;
  }
  // Unwrap CXXDefaultArgExpr to the default initializer so we get its
  // textual form (e.g. "1" for dim3's defaults) rather than empty source.
  const Expr *Inner = E;
  if (const auto *DAE = dyn_cast<CXXDefaultArgExpr>(E))
    Inner = DAE->getExpr();
  O["expr"] = getExprText(Inner, Ctx.getSourceManager(), Ctx.getLangOpts());
  setIntValue(O, Inner, Ctx);
  return O;
}

// Default {x:1, y:1, z:1}-with-empty-expr scalar (for missing dims).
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

// Strip parens, implicit casts, MaterializeTemporary, ExprWithCleanups.
static const Expr *peel(const Expr *E) {
  if (!E)
    return nullptr;
  return E->IgnoreParenImpCasts();
}

// Per-axis state for a dim3-shaped value at a particular program point.
// Each Expr* may be null to mean "use default 1" (or "symbolic" if Escaped).
struct Dim3Axes {
  const Expr *X = nullptr;
  const Expr *Y = nullptr;
  const Expr *Z = nullptr;
  // True iff we recognised the expression as a dim3 (whether via inline
  // construction or via a local var). False means the caller should fall
  // back to scalar treatment (`{x: <expr>, y: 1, z: 1}`).
  bool Resolved = false;
  // True iff the local var was potentially mutated via an external call
  // (passed by non-const reference, or had its address taken). For axes
  // we couldn't track explicitly we then prefer symbolic `var.x` form
  // over the misleading `1` default.
  bool Escaped = false;
  // Source name of the var, used for symbolic axis emission.
  std::string VarName;
};

static void setAxesFromCtor(const CXXConstructExpr *CE, Dim3Axes &A) {
  unsigned N = CE->getNumArgs();
  if (N >= 1)
    A.X = CE->getArg(0);
  if (N >= 2)
    A.Y = CE->getArg(1);
  if (N >= 3)
    A.Z = CE->getArg(2);
}

// Strip wrapper layers off an expression to find an inner CXXConstructExpr
// representing a dim3(...) construction. Returns null if the expression
// isn't a recognisable dim3 construction. Handles parens, implicit casts,
// CXXFunctionalCastExpr (Clang's representation of `dim3(x)` with exactly
// one explicit arg — distinct from CXXTemporaryObjectExpr for >=2 args),
// ExprWithCleanups, MaterializeTemporary, and copy/move constructors.
static const CXXConstructExpr *unwrapDim3RHS(const Expr *E) {
  for (int Steps = 0; E && Steps < 16; ++Steps) {
    E = E->IgnoreParenImpCasts();
    if (const auto *FCE = dyn_cast<CXXFunctionalCastExpr>(E)) {
      E = FCE->getSubExpr();
      continue;
    }
    if (const auto *EWC = dyn_cast<ExprWithCleanups>(E)) {
      E = EWC->getSubExpr();
      continue;
    }
    if (const auto *MTE = dyn_cast<MaterializeTemporaryExpr>(E)) {
      E = MTE->getSubExpr();
      continue;
    }
    if (const auto *CCE = dyn_cast<CXXConstructExpr>(E)) {
      const CXXConstructorDecl *Ctor = CCE->getConstructor();
      if (Ctor && (Ctor->isCopyConstructor() || Ctor->isMoveConstructor()) &&
          CCE->getNumArgs() == 1) {
        E = CCE->getArg(0);
        continue;
      }
      return CCE;
    }
    return nullptr;
  }
  return nullptr;
}

// Visitor that walks a function body looking for assignments to a specific
// dim3 var. Records, in source order, the latest known expression for each
// axis as of just before LaunchLoc. Handles:
//   var.x|y|z = E       -> updates the axis
//   var = dim3(...)     -> resets all three axes from the new ctor
//   var = <other>       -> clears all axes (we can't track it)
//   f(var)              -> if param is non-const ref, mark var escaped
//                          and clear all axes (subsequent stores re-track)
//   &var                -> mark var escaped, clear all axes
// Both `BinaryOperator(=)` (built-in scalar types — used for `var.x = E`)
// and `CXXOperatorCallExpr(operator=)` (class types — used for `var = ...`
// when dim3's assignment operator is invoked) are handled.
class Dim3FieldAssignVisitor
    : public RecursiveASTVisitor<Dim3FieldAssignVisitor> {
public:
  Dim3FieldAssignVisitor(const VarDecl *V, SourceLocation BeforeLoc,
                         const SourceManager &SM, Dim3Axes &Out)
      : Var(V), BeforeLoc(BeforeLoc), SM(SM), Out(Out) {}

  bool VisitBinaryOperator(BinaryOperator *BO) {
    if (BO->getOpcode() != BO_Assign)
      return true;
    if (!precedesLaunch(BO->getBeginLoc()))
      return true;
    handleAssign(BO->getLHS(), BO->getRHS());
    return true;
  }

  bool VisitCXXOperatorCallExpr(CXXOperatorCallExpr *OCE) {
    if (!precedesLaunch(OCE->getBeginLoc()))
      return true;
    if (OCE->getOperator() == OO_Equal && OCE->getNumArgs() == 2) {
      handleAssign(OCE->getArg(0), OCE->getArg(1));
      return true;
    }
    // Other operator calls treated as plain calls for escape analysis.
    handleCall(OCE);
    return true;
  }

  bool VisitCallExpr(CallExpr *CE) {
    // The launch's own use of var (as grid/block in cudaConfigureCall) is
    // not an escape; skip kernel-call exprs and their config arg.
    if (isa<CUDAKernelCallExpr>(CE))
      return true;
    if (!precedesLaunch(CE->getBeginLoc()))
      return true;
    handleCall(CE);
    return true;
  }

  bool VisitUnaryOperator(UnaryOperator *UO) {
    if (UO->getOpcode() != UO_AddrOf)
      return true;
    if (!precedesLaunch(UO->getBeginLoc()))
      return true;
    if (argIsOurVar(UO->getSubExpr()))
      markEscaped();
    return true;
  }

private:
  bool precedesLaunch(SourceLocation L) const {
    return SM.isBeforeInTranslationUnit(L, BeforeLoc);
  }

  void markEscaped() {
    Out.X = Out.Y = Out.Z = nullptr;
    Out.Escaped = true;
  }

  // True if `Arg` (after stripping parens + implicit casts) is a direct
  // DeclRefExpr to our var. By-value passes wrap the DRE in a
  // CXXConstructExpr (copy ctor), so they don't match — which is what we
  // want: by-value can't mutate the caller's var.
  bool argIsOurVar(const Expr *Arg) const {
    if (!Arg)
      return false;
    Arg = Arg->IgnoreParenImpCasts();
    if (const auto *DRE = dyn_cast<DeclRefExpr>(Arg))
      return DRE->getDecl() == Var;
    return false;
  }

  // Conservative escape check: pass-by-non-const-ref or unknown callee
  // signature -> assume the var may be mutated.
  bool isPotentiallyMutatingPass(const CallExpr *CE, unsigned ArgIdx) const {
    const FunctionDecl *FD = CE->getDirectCallee();
    if (!FD)
      return true; // unknown callee
    if (ArgIdx >= FD->getNumParams())
      return true; // variadic / signature mismatch
    QualType PT = FD->getParamDecl(ArgIdx)->getType();
    if (!PT->isReferenceType())
      return false;
    return !PT.getNonReferenceType().isConstQualified();
  }

  void handleCall(CallExpr *CE) {
    for (unsigned I = 0, N = CE->getNumArgs(); I < N; ++I) {
      if (!argIsOurVar(CE->getArg(I)))
        continue;
      if (isPotentiallyMutatingPass(CE, I)) {
        markEscaped();
        return;
      }
    }
  }

  void handleAssign(Expr *LHSRaw, Expr *RHS) {
    Expr *LHS = LHSRaw->IgnoreParenImpCasts();

    // var.x|y|z = ...
    if (auto *ME = dyn_cast<MemberExpr>(LHS)) {
      Expr *Base = ME->getBase()->IgnoreParenImpCasts();
      if (auto *DRE = dyn_cast<DeclRefExpr>(Base)) {
        if (DRE->getDecl() == Var) {
          StringRef N = ME->getMemberDecl()->getName();
          if (N == "x")
            Out.X = RHS;
          else if (N == "y")
            Out.Y = RHS;
          else if (N == "z")
            Out.Z = RHS;
        }
      }
      return;
    }

    // var = ...  (full reassignment)
    if (auto *DRE = dyn_cast<DeclRefExpr>(LHS)) {
      if (DRE->getDecl() == Var) {
        Out.X = Out.Y = Out.Z = nullptr;
        if (const CXXConstructExpr *CCE = unwrapDim3RHS(RHS))
          setAxesFromCtor(CCE, Out);
        // For any other RHS form we leave axes null. Symbolic default 1
        // is an acceptable under-claim; the alternative — keeping stale
        // values from prior stores — would be incorrect.
      }
    }
  }

  const VarDecl *Var;
  SourceLocation BeforeLoc;
  const SourceManager &SM;
  Dim3Axes &Out;
};

// Resolve a dim3 expression at the launch site to its per-axis values.
// Walks Clang's wrapper layers (implicit casts, copy/move ctors, parens,
// ExprWithCleanups, MaterializeTemporary). Two terminal cases:
//   * Inline `dim3(...)` construction -> use the ctor args directly.
//   * Reference to a local `dim3` var -> use the var's initializer plus any
//     `var.x|y|z = ...` field stores or `var = ...` reassignments that
//     lexically precede `LaunchLoc` within the enclosing function body.
//
// The reassignment scan is purely syntactic — we don't reason about
// control flow, so a conditional store still counts. That over-claims in
// rare cases but is much closer to user intent than the old "default
// (1,1,1)" behaviour for the default-construct + field-store idiom.
static Dim3Axes resolveDim3(const Expr *E, SourceLocation LaunchLoc,
                            ASTContext &Ctx) {
  Dim3Axes A;
  for (int Steps = 0; E && Steps < 16; ++Steps) {
    E = E->IgnoreParenImpCasts();
    if (const auto *FCE = dyn_cast<CXXFunctionalCastExpr>(E)) {
      E = FCE->getSubExpr();
      continue;
    }
    if (const auto *EWC = dyn_cast<ExprWithCleanups>(E)) {
      E = EWC->getSubExpr();
      continue;
    }
    if (const auto *MTE = dyn_cast<MaterializeTemporaryExpr>(E)) {
      E = MTE->getSubExpr();
      continue;
    }
    if (const auto *CCE = dyn_cast<CXXConstructExpr>(E)) {
      const CXXConstructorDecl *Ctor = CCE->getConstructor();
      if (Ctor && (Ctor->isCopyConstructor() || Ctor->isMoveConstructor()) &&
          CCE->getNumArgs() == 1) {
        E = CCE->getArg(0);
        continue;
      }
      setAxesFromCtor(CCE, A);
      A.Resolved = true;
      return A;
    }
    if (const auto *DRE = dyn_cast<DeclRefExpr>(E)) {
      const auto *VD = dyn_cast<VarDecl>(DRE->getDecl());
      if (!VD || !VD->isLocalVarDecl())
        return A;
      A.VarName = VD->getNameAsString();
      // Initial axis state from the var's initialiser, if any.
      if (VD->hasInit()) {
        const Expr *Init = VD->getInit()->IgnoreImplicit();
        if (const auto *InitCCE = dyn_cast<CXXConstructExpr>(Init))
          setAxesFromCtor(InitCCE, A);
      }
      // Then overlay any field-stores / reassignments / escapes before
      // the launch. (Escapes clear any axes accumulated up to that point;
      // later field-stores may re-track individual axes after escape.)
      const DeclContext *DC = VD->getParentFunctionOrMethod();
      if (const auto *FD = dyn_cast_or_null<FunctionDecl>(DC)) {
        if (Stmt *Body = FD->getBody()) {
          Dim3FieldAssignVisitor V(VD, LaunchLoc, Ctx.getSourceManager(), A);
          V.TraverseStmt(Body);
        }
      }
      A.Resolved = true;
      return A;
    }
    return A;
  }
  return A;
}

// {expr: "<varname>.<axis>", value: null} — used when we recognised the
// dim3 var but lost track of its axes due to an escape.
static json::Object makeSymbolicAxis(StringRef VarName, StringRef Axis) {
  json::Object O;
  O["expr"] = (VarName + "." + Axis).str();
  O["value"] = nullptr;
  return O;
}

// Given the RHS of a grid/block param, produce {x, y, z} scalars.
static void emitDim3(const Expr *E, SourceLocation LaunchLoc, ASTContext &Ctx,
                     json::Object &Out) {
  Dim3Axes A = resolveDim3(E, LaunchLoc, Ctx);
  if (A.Resolved) {
    auto axis = [&](const Expr *AxE, StringRef Name) -> json::Object {
      if (AxE)
        return makeScalar(AxE, Ctx);
      // No tracked expression for this axis: prefer symbolic var.<axis>
      // over the misleading "1" default when the var was potentially
      // mutated through an external call we can't analyse.
      if (A.Escaped && !A.VarName.empty())
        return makeSymbolicAxis(A.VarName, Name);
      return defaultOne();
    };
    Out["x"] = axis(A.X, "x");
    Out["y"] = axis(A.Y, "y");
    Out["z"] = axis(A.Z, "z");
    return;
  }
  // Scalar (integer) — applied to x, y/z default to 1.
  Out["x"] = makeScalar(E, Ctx);
  Out["y"] = defaultOne();
  Out["z"] = defaultOne();
}

// Best-effort name of the enclosing host function for a launch site.
// Walks the parent-map; if the immediate parent is a lambda's operator(),
// keep walking to prefer the nearest named function ancestor.
static std::string findHostFunction(const Stmt *S, ASTContext &Ctx) {
  DynTypedNodeList Parents = Ctx.getParents(*S);
  while (!Parents.empty()) {
    const DynTypedNode &P = Parents[0];
    if (const auto *FD = P.get<FunctionDecl>()) {
      if (const auto *MD = dyn_cast<CXXMethodDecl>(FD)) {
        if (MD->getParent() && MD->getParent()->isLambda()) {
          Parents = Ctx.getParents(*FD);
          continue;
        }
      }
      return FD->getQualifiedNameAsString();
    }
    if (const auto *PS = P.get<Stmt>()) {
      Parents = Ctx.getParents(*PS);
      continue;
    }
    if (const auto *PD = P.get<Decl>()) {
      Parents = Ctx.getParents(*PD);
      continue;
    }
    break;
  }
  return "";
}

// Walk a `cudaLaunchKernel`-style first argument [(const void*)&kernel] back
// to a FunctionDecl. Returns nullptr if it can't.
static const FunctionDecl *resolveLaunchKernelTarget(const Expr *E) {
  E = peel(E);
  if (!E)
    return nullptr;
  // Strip CStyleCastExpr / CXXReinterpretCastExpr etc.
  while (const auto *Cast = dyn_cast<CastExpr>(E)) {
    E = peel(Cast->getSubExpr());
    if (!E)
      return nullptr;
  }
  // Unary &
  if (const auto *UO = dyn_cast<UnaryOperator>(E)) {
    if (UO->getOpcode() == UO_AddrOf)
      E = peel(UO->getSubExpr());
  }
  if (!E)
    return nullptr;
  if (const auto *DRE = dyn_cast<DeclRefExpr>(E)) {
    return dyn_cast<FunctionDecl>(DRE->getDecl());
  }
  return nullptr;
}

// Build the args[] array given the kernel callee and the call arguments.
// Pairs each call arg with the corresponding parameter name from the kernel
// definition.
static json::Array makeArgs(const FunctionDecl *Kernel,
                            ArrayRef<const Expr *> CallArgs,
                            const ASTContext &Ctx) {
  json::Array Out;
  unsigned NumParams = Kernel ? Kernel->getNumParams() : 0;
  for (unsigned I = 0, N = CallArgs.size(); I < N; ++I) {
    json::Object A;
    A["position"] = static_cast<int64_t>(I);
    if (Kernel && I < NumParams) {
      const ParmVarDecl *P = Kernel->getParamDecl(I);
      A["param_name"] = P->getNameAsString();
    } else {
      A["param_name"] = "";
    }
    const Expr *E = CallArgs[I];
    A["expr"] = E ? getExprText(E, Ctx.getSourceManager(), Ctx.getLangOpts())
                  : "";
    // Skip "value" entirely for pointer args (per spec: expr is enough).
    if (E && !E->getType()->isPointerType())
      setIntValue(A, E, Ctx);
    Out.push_back(std::move(A));
  }
  return Out;
}

// Emit the source location object for a launch site, using the expansion
// location so macro-wrapped launches map to their use site.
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

// Produce the qualified name of the kernel and a template_args array.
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
// Visitor
// ---------------------------------------------------------------------------

class LaunchVisitor : public RecursiveASTVisitor<LaunchVisitor> {
public:
  LaunchVisitor(ASTContext &Ctx, json::Array &Launches, json::Array &Warnings)
      : Ctx(Ctx), Launches(Launches), Warnings(Warnings) {}

  // Walk into template instantiations so launches inside templated host
  // functions (e.g. `template<class T> void eval(...) { kernel<<<...>>>(...);
  // }`) reach us with concrete, resolved callees rather than dependent
  // unresolved-lookups.
  bool shouldVisitTemplateInstantiations() const { return true; }

  bool VisitCUDAKernelCallExpr(CUDAKernelCallExpr *KCE) {
    // Skip launches inside primary template bodies — we'll see the resolved
    // form when the template is instantiated.
    if (KCE->isInstantiationDependent())
      return true;
    const FunctionDecl *Kernel = KCE->getDirectCallee();

    // Couldn't statically resolve the callee (function-pointer indirection,
    // template parameter of function-pointer type, etc.). Per spec, skip
    // the entry but record a warning so the user can audit how many
    // launches we missed.
    if (!Kernel) {
      json::Object W;
      W["kind"] = "unresolved_kernel_callee";
      W["location"] = makeLocation(KCE->getBeginLoc(), Ctx.getSourceManager());
      W["host_function"] = findHostFunction(KCE, Ctx);
      Warnings.push_back(std::move(W));
      return true;
    }

    json::Object Entry;
    writeKernelName(Kernel, Entry);
    Entry["location"] =
        makeLocation(KCE->getBeginLoc(), Ctx.getSourceManager());
    Entry["host_function"] = findHostFunction(KCE, Ctx);

    // Config args: grid, block, sharedMem, stream.
    const CallExpr *Cfg = KCE->getConfig();
    const Expr *GridE = nullptr, *BlockE = nullptr, *ShmemE = nullptr,
               *StreamE = nullptr;
    if (Cfg) {
      unsigned N = Cfg->getNumArgs();
      if (N > 0)
        GridE = Cfg->getArg(0);
      if (N > 1)
        BlockE = Cfg->getArg(1);
      if (N > 2)
        ShmemE = Cfg->getArg(2);
      if (N > 3)
        StreamE = Cfg->getArg(3);
    }

    json::Object Grid, Block;
    SourceLocation LaunchLoc = KCE->getBeginLoc();
    emitDim3(GridE, LaunchLoc, Ctx, Grid);
    emitDim3(BlockE, LaunchLoc, Ctx, Block);
    Entry["grid"] = std::move(Grid);
    Entry["block"] = std::move(Block);
    Entry["shared_mem"] = ShmemE ? makeScalar(ShmemE, Ctx) : defaultZero();
    Entry["stream"] = StreamE ? makeScalar(StreamE, Ctx) : defaultZero();

    // Kernel arguments.
    SmallVector<const Expr *, 8> CallArgs;
    for (unsigned I = 0, N = KCE->getNumArgs(); I < N; ++I)
      CallArgs.push_back(KCE->getArg(I));
    Entry["args"] = makeArgs(Kernel, CallArgs, Ctx);

    Launches.push_back(std::move(Entry));
    return true;
  }

  bool VisitCallExpr(CallExpr *CE) {
    // CUDAKernelCallExpr is a subclass of CallExpr; skip it here so we don't
    // process triple-bracket launches twice.
    if (isa<CUDAKernelCallExpr>(CE))
      return true;
    if (CE->isInstantiationDependent())
      return true;

    const FunctionDecl *Callee = CE->getDirectCallee();
    if (!Callee)
      return true;
    StringRef Name = Callee->getName();
    if (Name != "cudaLaunchKernel" && Name != "cudaLaunchCooperativeKernel")
      return true;
    if (CE->getNumArgs() < 4)
      return true;

    const FunctionDecl *Kernel = resolveLaunchKernelTarget(CE->getArg(0));

    json::Object Entry;
    writeKernelName(Kernel, Entry);
    Entry["location"] = makeLocation(CE->getBeginLoc(), Ctx.getSourceManager());
    Entry["host_function"] = findHostFunction(CE, Ctx);
    Entry["launch_api"] = std::string(Name);

    json::Object Grid, Block;
    SourceLocation LaunchLoc = CE->getBeginLoc();
    emitDim3(CE->getArg(1), LaunchLoc, Ctx, Grid);
    emitDim3(CE->getArg(2), LaunchLoc, Ctx, Block);
    Entry["grid"] = std::move(Grid);
    Entry["block"] = std::move(Block);

    // arg array, sharedMem, stream — positions vary slightly by API but
    // both have signature (func, gridDim, blockDim, void** args, size_t
    // sharedMem, cudaStream_t stream).
    Entry["shared_mem"] = CE->getNumArgs() > 4
                              ? makeScalar(CE->getArg(4), Ctx)
                              : defaultZero();
    Entry["stream"] = CE->getNumArgs() > 5
                          ? makeScalar(CE->getArg(5), Ctx)
                          : defaultZero();

    // Best-effort: we don't try to crack the void** args[] aggregate. Emit
    // empty args plus a note explaining why.
    Entry["args"] = json::Array{};
    Entry["notes"] = "cudaLaunchKernel: kernel-arg aggregate not inspected";

    if (!Kernel) {
      json::Object W;
      W["kind"] = "unresolved_launch_target";
      W["location"] =
          makeLocation(CE->getBeginLoc(), Ctx.getSourceManager());
      W["api"] = std::string(Name);
      Warnings.push_back(std::move(W));
    }

    Launches.push_back(std::move(Entry));
    return true;
  }

private:
  ASTContext &Ctx;
  json::Array &Launches;
  json::Array &Warnings;
};

// ---------------------------------------------------------------------------
// Driver
// ---------------------------------------------------------------------------

class LaunchConsumer : public ASTConsumer {
public:
  LaunchConsumer(raw_ostream &Out) : Out(Out) {}

  void HandleTranslationUnit(ASTContext &Ctx) override {
    json::Array Launches;
    json::Array Warnings;
    LaunchVisitor V(Ctx, Launches, Warnings);
    V.TraverseDecl(Ctx.getTranslationUnitDecl());

    json::Object Doc;
    Doc["schema_version"] = 1;

    // Best-guess TU path: the main file.
    const SourceManager &SM = Ctx.getSourceManager();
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
