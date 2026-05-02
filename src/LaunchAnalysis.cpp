//===--- LaunchAnalysis.cpp - CUDA kernel-launch analysis ----------------===//
//
// Implementation of the shared launch-site analysis. Walks the TU,
// recognises every triple-bracket / runtime-API launch, resolves dim3
// arguments through local-var tracking with field-store overlay and
// escape detection, and produces structured LaunchRecord / LaunchWarning
// values for downstream emitters.
//
//===----------------------------------------------------------------------===//

#include "LaunchAnalysis.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Basic/SourceLocation.h"
#include "clang/Basic/SourceManager.h"

using namespace clang;

namespace cuda_launch {

namespace {

// ---------------------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------------------

static const Expr *peel(const Expr *E) {
  if (!E)
    return nullptr;
  return E->IgnoreParenImpCasts();
}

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
    handleCall(OCE);
    return true;
  }

  bool VisitCallExpr(CallExpr *CE) {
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

  bool argIsOurVar(const Expr *Arg) const {
    if (!Arg)
      return false;
    Arg = Arg->IgnoreParenImpCasts();
    if (const auto *DRE = dyn_cast<DeclRefExpr>(Arg))
      return DRE->getDecl() == Var;
    return false;
  }

  bool isPotentiallyMutatingPass(const CallExpr *CE, unsigned ArgIdx) const {
    const FunctionDecl *FD = CE->getDirectCallee();
    if (!FD)
      return true;
    if (ArgIdx >= FD->getNumParams())
      return true;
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

    if (auto *DRE = dyn_cast<DeclRefExpr>(LHS)) {
      if (DRE->getDecl() == Var) {
        Out.X = Out.Y = Out.Z = nullptr;
        if (const CXXConstructExpr *CCE = unwrapDim3RHS(RHS))
          setAxesFromCtor(CCE, Out);
      }
    }
  }

  const VarDecl *Var;
  SourceLocation BeforeLoc;
  const SourceManager &SM;
  Dim3Axes &Out;
};

// Resolve a dim3 expression at the launch site to its per-axis values.
static Dim3Axes resolveDim3(const Expr *E, SourceLocation LaunchLoc,
                            ASTContext &Ctx) {
  Dim3Axes A;
  A.Original = E;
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
      if (VD->hasInit()) {
        const Expr *Init = VD->getInit()->IgnoreImplicit();
        if (const auto *InitCCE = dyn_cast<CXXConstructExpr>(Init))
          setAxesFromCtor(InitCCE, A);
      }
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

// Best-effort enclosing host function for a launch site. Walks the
// parent-map; if the immediate parent is a lambda's operator(), keep
// walking to prefer the nearest named function ancestor.
static const FunctionDecl *findHostFunction(const Stmt *S, ASTContext &Ctx) {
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
      return FD;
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
  return nullptr;
}

// Walk a `cudaLaunchKernel`-style first argument [(const void*)&kernel] back
// to a FunctionDecl. Returns nullptr if it can't.
static const FunctionDecl *resolveLaunchKernelTarget(const Expr *E) {
  E = peel(E);
  if (!E)
    return nullptr;
  while (const auto *Cast = dyn_cast<CastExpr>(E)) {
    E = peel(Cast->getSubExpr());
    if (!E)
      return nullptr;
  }
  if (const auto *UO = dyn_cast<UnaryOperator>(E)) {
    if (UO->getOpcode() == UO_AddrOf)
      E = peel(UO->getSubExpr());
  }
  if (!E)
    return nullptr;
  if (const auto *DRE = dyn_cast<DeclRefExpr>(E))
    return dyn_cast<FunctionDecl>(DRE->getDecl());
  return nullptr;
}

// ---------------------------------------------------------------------------
// Visitor
// ---------------------------------------------------------------------------

class LaunchVisitor : public RecursiveASTVisitor<LaunchVisitor> {
public:
  LaunchVisitor(ASTContext &Ctx, std::vector<LaunchRecord> &Launches,
                std::vector<LaunchWarning> &Warnings)
      : Ctx(Ctx), Launches(Launches), Warnings(Warnings) {}

  // Walk into template instantiations so launches inside templated host
  // functions reach us with concrete, resolved callees rather than
  // dependent unresolved-lookups.
  bool shouldVisitTemplateInstantiations() const { return true; }

  bool VisitCUDAKernelCallExpr(CUDAKernelCallExpr *KCE) {
    if (KCE->isInstantiationDependent())
      return true;
    const FunctionDecl *Kernel = KCE->getDirectCallee();

    if (!Kernel) {
      LaunchWarning W;
      W.Reason = LaunchWarning::Kind::UnresolvedKernelCallee;
      W.Loc = KCE->getBeginLoc();
      W.HostFunction = findHostFunction(KCE, Ctx);
      Warnings.push_back(std::move(W));
      return true;
    }

    LaunchRecord R;
    R.LaunchForm = LaunchRecord::Form::TripleBracket;
    R.Kernel = Kernel;
    R.HostFunction = findHostFunction(KCE, Ctx);
    R.Loc = KCE->getBeginLoc();

    const CallExpr *Cfg = KCE->getConfig();
    const Expr *GridE = nullptr, *BlockE = nullptr;
    if (Cfg) {
      unsigned N = Cfg->getNumArgs();
      if (N > 0) GridE = Cfg->getArg(0);
      if (N > 1) BlockE = Cfg->getArg(1);
      if (N > 2) R.SharedMem = Cfg->getArg(2);
      if (N > 3) R.Stream = Cfg->getArg(3);
    }

    SourceLocation LaunchLoc = KCE->getBeginLoc();
    R.Grid = resolveDim3(GridE, LaunchLoc, Ctx);
    R.Block = resolveDim3(BlockE, LaunchLoc, Ctx);

    R.Args.reserve(KCE->getNumArgs());
    for (unsigned I = 0, N = KCE->getNumArgs(); I < N; ++I)
      R.Args.push_back(KCE->getArg(I));

    Launches.push_back(std::move(R));
    return true;
  }

  bool VisitCallExpr(CallExpr *CE) {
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

    LaunchRecord R;
    R.LaunchForm = LaunchRecord::Form::RuntimeAPI;
    R.LaunchAPI = std::string(Name);
    R.Kernel = Kernel;
    R.HostFunction = findHostFunction(CE, Ctx);
    R.Loc = CE->getBeginLoc();

    SourceLocation LaunchLoc = CE->getBeginLoc();
    R.Grid = resolveDim3(CE->getArg(1), LaunchLoc, Ctx);
    R.Block = resolveDim3(CE->getArg(2), LaunchLoc, Ctx);

    if (CE->getNumArgs() > 4) R.SharedMem = CE->getArg(4);
    if (CE->getNumArgs() > 5) R.Stream = CE->getArg(5);

    // Best-effort: we don't try to crack the void** args[] aggregate.
    // R.Args stays empty; the emitter is expected to surface that.

    Launches.push_back(std::move(R));

    if (!Kernel) {
      LaunchWarning W;
      W.Reason = LaunchWarning::Kind::UnresolvedKernelCallee;
      W.Loc = CE->getBeginLoc();
      W.HostFunction = findHostFunction(CE, Ctx);
      W.API = std::string(Name);
      Warnings.push_back(std::move(W));
    }

    return true;
  }

private:
  ASTContext &Ctx;
  std::vector<LaunchRecord> &Launches;
  std::vector<LaunchWarning> &Warnings;
};

} // namespace

LaunchAnalysisResult analyzeLaunches(ASTContext &Ctx) {
  LaunchAnalysisResult Result;
  LaunchVisitor V(Ctx, Result.Launches, Result.Warnings);
  V.TraverseDecl(Ctx.getTranslationUnitDecl());
  return Result;
}

} // namespace cuda_launch
