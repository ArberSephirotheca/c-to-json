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
#include "llvm/ADT/DenseSet.h"

#include <deque>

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
      if (!VD)
        return A;
      // File-scope const dim3 is final after init — `const` prohibits
      // field writes, so the ctor expression is the whole story. Skip
      // the field-assignment scan (which only looks inside one function
      // anyway) and use the init's CXXConstructExpr as authoritative.
      if (!VD->isLocalVarDecl()) {
        if (!VD->getType().isConstQualified() || !VD->hasInit())
          return A;
        A.VarName = VD->getNameAsString();
        const Expr *Init = VD->getInit()->IgnoreImplicit();
        if (const auto *InitCCE = dyn_cast<CXXConstructExpr>(Init)) {
          setAxesFromCtor(InitCCE, A);
          A.Resolved = true;
        }
        return A;
      }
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

// ---------------------------------------------------------------------------
// Path-condition collection
// ---------------------------------------------------------------------------

// True if Cond contains anything that disqualifies it from being a sound
// per-execution conjunct: a CallExpr (whose return value can change), a
// side-effecting operator, a volatile DeclRef, a non-local DeclRef, or a
// member access (mutability of `this` is hard to bound here).
class HasDisqualifierVisitor
    : public RecursiveASTVisitor<HasDisqualifierVisitor> {
public:
  bool Found = false;

  bool VisitCallExpr(CallExpr *) { return Found = true, false; }
  bool VisitCXXOperatorCallExpr(CXXOperatorCallExpr *) {
    return Found = true, false;
  }
  bool VisitMemberExpr(MemberExpr *) { return Found = true, false; }
  bool VisitCXXThisExpr(CXXThisExpr *) { return Found = true, false; }
  bool VisitBinaryOperator(BinaryOperator *BO) {
    if (BO->isAssignmentOp() || BO->isCompoundAssignmentOp())
      return Found = true, false;
    return true;
  }
  bool VisitUnaryOperator(UnaryOperator *UO) {
    if (UO->isIncrementDecrementOp())
      return Found = true, false;
    return true;
  }
  bool VisitDeclRefExpr(DeclRefExpr *DRE) {
    const auto *VD = dyn_cast<VarDecl>(DRE->getDecl());
    if (!VD)
      return true; // function refs in cond are part of CallExpr (already caught)
    if (VD->getType().isVolatileQualified())
      return Found = true, false;
    // Non-local: anything that's not a local var / parameter of *some*
    // function. We rely on the host-locality check (separate pass) to
    // catch refs to vars from *another* function — here we just reject
    // file-scope / static-storage decls.
    if (!VD->isLocalVarDecl() && !isa<ParmVarDecl>(VD))
      return Found = true, false;
    return true;
  }
};

// Collect every VarDecl referenced in Cond's free-var set (i.e. all
// DeclRefExprs to VarDecls).
class CollectFreeVarsVisitor
    : public RecursiveASTVisitor<CollectFreeVarsVisitor> {
public:
  llvm::SmallVector<const VarDecl *, 8> Vars;
  bool VisitDeclRefExpr(DeclRefExpr *DRE) {
    if (const auto *VD = dyn_cast<VarDecl>(DRE->getDecl()))
      Vars.push_back(VD);
    return true;
  }
};

// True if any `&V` UnaryOperator appears anywhere in Body (used as an
// "address taken anywhere in host function" check — once the address
// escapes, V can be mutated through the pointer at any later point).
class AddressTakenVisitor
    : public RecursiveASTVisitor<AddressTakenVisitor> {
public:
  AddressTakenVisitor(const VarDecl *V) : V(V) {}
  bool Found = false;
  bool VisitUnaryOperator(UnaryOperator *UO) {
    if (UO->getOpcode() != UO_AddrOf)
      return true;
    const Expr *Sub = UO->getSubExpr();
    if (!Sub)
      return true;
    Sub = Sub->IgnoreParenImpCasts();
    if (const auto *DRE = dyn_cast<DeclRefExpr>(Sub))
      if (DRE->getDecl() == V)
        return Found = true, false;
    return true;
  }
private:
  const VarDecl *V;
};

// True if V is assigned (`=`, `+=`, `++`/`--`) or passed by non-const
// reference in the source range [FromLoc, ToLoc) within Body.
class MutatedInRangeVisitor
    : public RecursiveASTVisitor<MutatedInRangeVisitor> {
public:
  MutatedInRangeVisitor(const VarDecl *V, SourceLocation FromLoc,
                        SourceLocation ToLoc, const SourceManager &SM)
      : V(V), FromLoc(FromLoc), ToLoc(ToLoc), SM(SM) {}
  // Range-less mode: report a write to V anywhere in the traversed
  // subtree, ignoring source position. Used to scan a whole loop body
  // where a write after the launch still reaches it via the back-edge.
  MutatedInRangeVisitor(const VarDecl *V, const SourceManager &SM)
      : V(V), SM(SM), NoRange(true) {}
  bool Found = false;

  bool VisitBinaryOperator(BinaryOperator *BO) {
    if (!BO->isAssignmentOp() && !BO->isCompoundAssignmentOp())
      return true;
    if (!inRange(BO->getBeginLoc()))
      return true;
    if (refersToOurVar(BO->getLHS()))
      return Found = true, false;
    return true;
  }

  bool VisitUnaryOperator(UnaryOperator *UO) {
    if (!UO->isIncrementDecrementOp())
      return true;
    if (!inRange(UO->getBeginLoc()))
      return true;
    if (refersToOurVar(UO->getSubExpr()))
      return Found = true, false;
    return true;
  }

  bool VisitCallExpr(CallExpr *CE) {
    if (!inRange(CE->getBeginLoc()))
      return true;
    const FunctionDecl *FD = CE->getDirectCallee();
    for (unsigned I = 0, N = CE->getNumArgs(); I < N; ++I) {
      if (!refersToOurVar(CE->getArg(I)))
        continue;
      if (!FD || I >= FD->getNumParams())
        return Found = true, false; // unknown signature: assume mutating
      QualType PT = FD->getParamDecl(I)->getType();
      if (PT->isReferenceType() &&
          !PT.getNonReferenceType().isConstQualified())
        return Found = true, false;
    }
    return true;
  }

private:
  bool inRange(SourceLocation L) const {
    if (NoRange)
      return true;
    return !SM.isBeforeInTranslationUnit(L, FromLoc) &&
           SM.isBeforeInTranslationUnit(L, ToLoc);
  }
  bool refersToOurVar(const Expr *E) const {
    if (!E)
      return false;
    E = E->IgnoreParenImpCasts();
    if (const auto *DRE = dyn_cast<DeclRefExpr>(E))
      return DRE->getDecl() == V;
    return false;
  }
  const VarDecl *V;
  SourceLocation FromLoc, ToLoc;
  const SourceManager &SM;
  bool NoRange = false;
};

// Decide whether Cond is a sound conjunct at the launch under the
// conservative drop rule:
//   * Cond contains no disqualifier (call, side-effect, volatile, non-local
//     DeclRef, MemberExpr / `this`).
//   * Every free local var V in Cond is host-local, not address-taken
//     anywhere in the host body, and not assigned / passed by non-const
//     reference in [FromLoc, ToLoc).
static bool isSoundConjunct(const Expr *Cond, const FunctionDecl *Host,
                            SourceLocation FromLoc, SourceLocation ToLoc,
                            ASTContext &Ctx) {
  if (!Cond || !Host || !Host->getBody())
    return false;

  HasDisqualifierVisitor HD;
  HD.TraverseStmt(const_cast<Expr *>(Cond));
  if (HD.Found)
    return false;

  CollectFreeVarsVisitor CV;
  CV.TraverseStmt(const_cast<Expr *>(Cond));

  Stmt *Body = Host->getBody();
  const SourceManager &SM = Ctx.getSourceManager();

  for (const VarDecl *V : CV.Vars) {
    // Host-local: declared inside Host (params or locals).
    const DeclContext *DC = V->getParentFunctionOrMethod();
    if (DC != Host)
      return false;

    AddressTakenVisitor AT(V);
    AT.TraverseStmt(Body);
    if (AT.Found)
      return false;

    MutatedInRangeVisitor MV(V, FromLoc, ToLoc, SM);
    MV.TraverseStmt(Body);
    if (MV.Found)
      return false;
  }
  return true;
}

// True if V is host-local and its value is stable in [FromLoc, ToLoc).
// Mirrors the per-var checks inside isSoundConjunct's loop body so a
// synthetic conjunct (e.g. `V >= E0` from a for-init) can reuse the
// same freshness rules without going through CollectFreeVarsVisitor.
static bool isSoundVarRef(const VarDecl *V, const FunctionDecl *Host,
                          SourceLocation FromLoc, SourceLocation ToLoc,
                          ASTContext &Ctx) {
  if (!V || !Host || !Host->getBody())
    return false;
  if (V->getParentFunctionOrMethod() != Host)
    return false;
  Stmt *Body = Host->getBody();
  const SourceManager &SM = Ctx.getSourceManager();

  AddressTakenVisitor AT(V);
  AT.TraverseStmt(Body);
  if (AT.Found)
    return false;

  MutatedInRangeVisitor MV(V, FromLoc, ToLoc, SM);
  MV.TraverseStmt(Body);
  if (MV.Found)
    return false;
  return true;
}

// Try to characterize FS as a monotone single-var loop:
//   * init declares (or assigns) exactly one VarDecl V to expression E0,
//   * inc is one of `++V` / `V++` / `--V` / `V--` / `V += C` / `V -= C`
//     where C is a positive IntegerLiteral.
// On success, set OutVar=V, OutInitExpr=E0, OutKind=Ge for increasing
// loops and Le for decreasing loops, and return true.
static bool
characterizeMonotoneFor(const ForStmt *FS, const VarDecl *&OutVar,
                        const Expr *&OutInitExpr,
                        LaunchRecord::PathConjunct::Kind &OutKind) {
  const Stmt *InitS = FS->getInit();
  if (!InitS)
    return false;
  const VarDecl *V = nullptr;
  const Expr *E0 = nullptr;
  if (const auto *DS = dyn_cast<DeclStmt>(InitS)) {
    if (!DS->isSingleDecl())
      return false;
    const auto *VD = dyn_cast<VarDecl>(DS->getSingleDecl());
    if (!VD || !VD->hasInit())
      return false;
    V = VD;
    E0 = VD->getInit();
  } else if (const auto *BO = dyn_cast<BinaryOperator>(InitS)) {
    if (BO->getOpcode() != BO_Assign)
      return false;
    const auto *DRE = dyn_cast<DeclRefExpr>(peel(BO->getLHS()));
    if (!DRE)
      return false;
    const auto *VD = dyn_cast<VarDecl>(DRE->getDecl());
    if (!VD)
      return false;
    V = VD;
    E0 = BO->getRHS();
  } else {
    return false;
  }

  const Expr *IncE = FS->getInc();
  if (!IncE)
    return false;
  IncE = IncE->IgnoreParenImpCasts();

  auto refersToOurVar = [V](const Expr *E) {
    if (!E)
      return false;
    E = E->IgnoreParenImpCasts();
    if (const auto *DRE = dyn_cast<DeclRefExpr>(E))
      return DRE->getDecl() == V;
    return false;
  };

  LaunchRecord::PathConjunct::Kind K;
  if (const auto *UO = dyn_cast<UnaryOperator>(IncE)) {
    if (!refersToOurVar(UO->getSubExpr()))
      return false;
    switch (UO->getOpcode()) {
    case UO_PreInc:
    case UO_PostInc:
      K = LaunchRecord::PathConjunct::Kind::Ge;
      break;
    case UO_PreDec:
    case UO_PostDec:
      K = LaunchRecord::PathConjunct::Kind::Le;
      break;
    default:
      return false;
    }
  } else if (const auto *CAO = dyn_cast<CompoundAssignOperator>(IncE)) {
    if (!refersToOurVar(CAO->getLHS()))
      return false;
    const auto *IL =
        dyn_cast<IntegerLiteral>(CAO->getRHS()->IgnoreParenImpCasts());
    // IntegerLiterals are non-negative in Clang (a leading `-` is a
    // separate UnaryOperator), so non-zero is equivalent to positive.
    if (!IL || IL->getValue() == 0)
      return false;
    if (CAO->getOpcode() == BO_AddAssign)
      K = LaunchRecord::PathConjunct::Kind::Ge;
    else if (CAO->getOpcode() == BO_SubAssign)
      K = LaunchRecord::PathConjunct::Kind::Le;
    else
      return false;
  } else {
    return false;
  }

  OutVar = V;
  OutInitExpr = E0;
  OutKind = K;
  return true;
}

// Walk parents of Launch up to its host FunctionDecl, collecting one
// PathConjunct per enclosing if/while/for. else-branches contribute a
// negated conjunct. do/while and switch contribute nothing. Each
// conjunct passes through isSoundConjunct before being kept.
static void collectPathCondition(
    const Stmt *Launch, const FunctionDecl *Host, ASTContext &Ctx,
    std::vector<LaunchRecord::PathConjunct> &Out) {
  if (!Launch || !Host)
    return;
  const Stmt *Prev = Launch;
  SourceLocation LaunchLoc = Launch->getBeginLoc();
  DynTypedNodeList Parents = Ctx.getParents(*Launch);
  while (!Parents.empty()) {
    const DynTypedNode &P = Parents[0];

    auto recordCond = [&](const Expr *Cond, bool Negated,
                          SourceLocation BranchEntry) {
      if (!Cond)
        return;
      if (!isSoundConjunct(Cond, Host, BranchEntry, LaunchLoc, Ctx))
        return;
      LaunchRecord::PathConjunct PC;
      PC.Cond = Cond;
      PC.Negated = Negated;
      Out.push_back(PC);
    };

    if (const auto *IS = P.get<IfStmt>()) {
      bool InThen = (IS->getThen() == Prev);
      bool InElse = (IS->getElse() == Prev);
      if (InThen)
        recordCond(IS->getCond(), /*Negated=*/false,
                   IS->getThen()->getBeginLoc());
      else if (InElse)
        recordCond(IS->getCond(), /*Negated=*/true,
                   IS->getElse()->getBeginLoc());
      Prev = IS;
      Parents = Ctx.getParents(*IS);
      continue;
    }
    if (const auto *WS = P.get<WhileStmt>()) {
      if (WS->getBody() == Prev)
        recordCond(WS->getCond(), /*Negated=*/false,
                   WS->getBody()->getBeginLoc());
      Prev = WS;
      Parents = Ctx.getParents(*WS);
      continue;
    }
    if (const auto *FS = P.get<ForStmt>()) {
      if (FS->getBody() == Prev) {
        SourceLocation BodyBegin = FS->getBody()->getBeginLoc();
        if (FS->getCond())
          recordCond(FS->getCond(), /*Negated=*/false, BodyBegin);
        // Synthetic init-bound: for `for (int v = E0; ...; ++v)` we
        // know `v >= E0` at the launch site (and `v <= E0` for the
        // decrementing case). Same freshness rules as Plain conjuncts.
        const VarDecl *IV = nullptr;
        const Expr *IE = nullptr;
        LaunchRecord::PathConjunct::Kind IK =
            LaunchRecord::PathConjunct::Kind::Plain;
        if (characterizeMonotoneFor(FS, IV, IE, IK) &&
            isSoundConjunct(IE, Host, BodyBegin, LaunchLoc, Ctx) &&
            isSoundVarRef(IV, Host, BodyBegin, LaunchLoc, Ctx)) {
          LaunchRecord::PathConjunct PC;
          PC.K = IK;
          PC.Var = IV;
          PC.Bound = IE;
          Out.push_back(PC);
        }
      }
      Prev = FS;
      Parents = Ctx.getParents(*FS);
      continue;
    }
    // do/while, switch, and any wrapping Stmt: skip without contributing.
    if (const auto *PS = P.get<Stmt>()) {
      Prev = PS;
      Parents = Ctx.getParents(*PS);
      continue;
    }
    if (const auto *PD = P.get<Decl>()) {
      // We hit the FunctionDecl (or some other Decl); end of walk.
      (void)PD;
      break;
    }
    break;
  }
}

// ---------------------------------------------------------------------------
// Const-binding collection
// ---------------------------------------------------------------------------

// Scan the host body and classify every write that involves V:
//   - SimpleAssigns: every plain `V = E` BinaryOperator (BO_Assign whose
//     LHS, after peeling parens/casts, is a DeclRefExpr to V).
//   - OtherWrite:    set if V appears as the target of a compound assign,
//                    a ++/--, or as a non-const-reference call argument.
// Together they support the "assign-as-init" rule for VarDecls without an
// initialiser: if SimpleAssigns has exactly one entry, OtherWrite is false,
// and that one assignment dominates the launch (caller's source-order +
// not-inside-loop check), the var's value at the launch is statically
// equal to that assignment's RHS.
class FindDefiningAssignmentVisitor
    : public RecursiveASTVisitor<FindDefiningAssignmentVisitor> {
public:
  explicit FindDefiningAssignmentVisitor(const VarDecl *V) : V(V) {}

  llvm::SmallVector<BinaryOperator *, 4> SimpleAssigns;
  bool OtherWrite = false;

  bool VisitBinaryOperator(BinaryOperator *BO) {
    if (BO->getOpcode() == BO_Assign) {
      if (refersToOurVar(BO->getLHS()))
        SimpleAssigns.push_back(BO);
    } else if (BO->isCompoundAssignmentOp()) {
      if (refersToOurVar(BO->getLHS()))
        OtherWrite = true;
    }
    return true;
  }
  bool VisitUnaryOperator(UnaryOperator *UO) {
    if (UO->isIncrementDecrementOp() && refersToOurVar(UO->getSubExpr()))
      OtherWrite = true;
    return true;
  }
  bool VisitCallExpr(CallExpr *CE) {
    const FunctionDecl *FD = CE->getDirectCallee();
    for (unsigned I = 0, N = CE->getNumArgs(); I < N; ++I) {
      if (!refersToOurVar(CE->getArg(I)))
        continue;
      if (!FD || I >= FD->getNumParams()) {
        OtherWrite = true;
        continue;
      }
      QualType PT = FD->getParamDecl(I)->getType();
      if (PT->isReferenceType() &&
          !PT.getNonReferenceType().isConstQualified())
        OtherWrite = true;
    }
    return true;
  }

private:
  bool refersToOurVar(const Expr *E) const {
    if (!E)
      return false;
    E = E->IgnoreParenImpCasts();
    if (const auto *DRE = dyn_cast<DeclRefExpr>(E))
      return DRE->getDecl() == V;
    return false;
  }
  const VarDecl *V;
};

// True if S is inside any loop construct (ForStmt / WhileStmt / DoStmt /
// CXXForRangeStmt) whose enclosing function is Host. Used to ensure the
// defining assignment for an assign-as-init binding fires at most once
// before the launch.
static bool isInsideLoop(const Stmt *S, const FunctionDecl *Host,
                         ASTContext &Ctx) {
  DynTypedNodeList Parents = Ctx.getParents(*S);
  while (!Parents.empty()) {
    const DynTypedNode &P = Parents[0];
    if (P.get<ForStmt>() || P.get<WhileStmt>() || P.get<DoStmt>() ||
        P.get<CXXForRangeStmt>())
      return true;
    if (const auto *FD = P.get<FunctionDecl>())
      return FD != Host;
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
  return false;
}

// Collect every loop statement in a subtree (for / while / do / range-for).
class CollectLoopsVisitor : public RecursiveASTVisitor<CollectLoopsVisitor> {
public:
  std::vector<const Stmt *> Loops;
  bool VisitForStmt(ForStmt *S) { return Loops.push_back(S), true; }
  bool VisitWhileStmt(WhileStmt *S) { return Loops.push_back(S), true; }
  bool VisitDoStmt(DoStmt *S) { return Loops.push_back(S), true; }
  bool VisitCXXForRangeStmt(CXXForRangeStmt *S) {
    return Loops.push_back(S), true;
  }
};

// The repeating sub-statement of a loop (its body), or null if L is not a
// loop. A for-loop's init clause is deliberately excluded: it runs once,
// not once per iteration.
static const Stmt *loopBody(const Stmt *L) {
  if (const auto *FS = dyn_cast<ForStmt>(L))
    return FS->getBody();
  if (const auto *WS = dyn_cast<WhileStmt>(L))
    return WS->getBody();
  if (const auto *DS = dyn_cast<DoStmt>(L))
    return DS->getBody();
  if (const auto *RS = dyn_cast<CXXForRangeStmt>(L))
    return RS->getBody();
  return nullptr;
}

// True if V's initialiser characterises only the launch's *first*
// iteration because a loop reassigns V across its back-edge. Concretely:
// some loop L lexically encloses the launch, does NOT re-run V's
// declaration each iteration (V is declared outside L's repeating body),
// and writes to V somewhere inside L. On the second and later iterations
// that write reaches the launch, so V no longer equals its initialiser
// and the binding would be unsound. Dropping it is sound and defers to
// the consumer. See report.md (egs-cuda `init`): `bool init = true;`
// declared before a do/while, reassigned `init = false;` in the loop body
// after the launch — the write is after the launch in source order (so
// the [decl, launch) forward scan misses it) but before it on the
// back-edge.
static bool reassignedAcrossLoopBackEdge(const VarDecl *V,
                                         const LaunchRecord &R,
                                         ASTContext &Ctx) {
  const FunctionDecl *Host = R.HostFunction;
  if (!Host || !Host->getBody())
    return false;
  Stmt *Body = Host->getBody();
  const SourceManager &SM = Ctx.getSourceManager();

  CollectLoopsVisitor CL;
  CL.TraverseStmt(Body);

  const SourceLocation DeclLoc = V->getBeginLoc();
  for (const Stmt *L : CL.Loops) {
    // L must lexically enclose the launch site.
    if (SM.isBeforeInTranslationUnit(R.Loc, L->getBeginLoc()) ||
        SM.isBeforeInTranslationUnit(L->getEndLoc(), R.Loc))
      continue;
    // If V is declared inside L's repeating body, the declaration (and
    // thus the initialiser) re-runs every iteration, so V is stable at
    // the launch no matter what later writes do.
    if (const Stmt *B = loopBody(L))
      if (!SM.isBeforeInTranslationUnit(DeclLoc, B->getBeginLoc()) &&
          SM.isBeforeInTranslationUnit(DeclLoc, B->getEndLoc()))
        continue;
    // Any write to V anywhere in L reaches the launch on a later
    // iteration via the back-edge.
    MutatedInRangeVisitor MV(V, SM);
    MV.TraverseStmt(const_cast<Stmt *>(L));
    if (MV.Found)
      return true;
  }
  return false;
}

// Populate R.ConstBindings: every host-local VarDecl reachable from the
// launch's emitted expressions (Grid / Block / Args / PathCondition),
// transitively through each binding's initialiser, and whose value at the
// launch site is statically guaranteed to equal a known expression. Use
// sites are not rewritten — this is a separate channel that surfaces
// `name == init` equalities to downstream consumers without touching
// identifiers in the original slots.
//
// Bindings come from two sources:
//   1. V has an initialiser. Init expression = V->getInit().
//   2. V has no initialiser, but exactly one plain assignment `V = E`
//      appears in the host body, not inside a loop, with no other writes
//      to V. Init expression = that assignment's RHS. Closes the common
//      `int BlockDimX; ... BlockDimX = 100;` pattern.
//
// Filters (applied to both sources):
//   - Decl must be a local var of the host function.
//   - Decl's address must not be taken anywhere in the host body (a
//     pointer cast could in principle mutate it, defeating the
//     guarantee — be conservative).
//   - `const`-qualified vars with init: the language rules out
//     reassignment; the address-taken check above is the only extra
//     safety we need.
//   - Non-`const` vars with init: must additionally pass
//     `MutatedInRangeVisitor` in [V's end loc, R.Loc), i.e. not
//     reassigned, incremented, or passed by non-const reference between
//     the declaration and the launch. Calls to opaque functions whose
//     signature we can't see are conservatively treated as mutating;
//     this is fine for the non-const path (we just drop the binding)
//     but would be too aggressive for `const` vars, hence the split.
//     They must also pass `reassignedAcrossLoopBackEdge`: a write that
//     is textually after the launch but reaches it again via a loop
//     back-edge would leave the init valid on the first iteration only.
//   - Assign-as-init vars: the FindDefiningAssignmentVisitor pass
//     subsumes the freshness check (it scans the whole body, not just a
//     range, and rejects any non-simple write).
// Bindings are emitted in source order for deterministic output.
static void collectConstBindings(LaunchRecord &R, ASTContext &Ctx) {
  if (!R.HostFunction || !R.HostFunction->getBody())
    return;
  Stmt *Body = R.HostFunction->getBody();
  const SourceManager &SM = Ctx.getSourceManager();

  llvm::DenseSet<const VarDecl *> Seen;
  std::deque<const VarDecl *> Queue;

  auto enqueueFreeVars = [&](const Expr *E) {
    if (!E)
      return;
    CollectFreeVarsVisitor CV;
    CV.TraverseStmt(const_cast<Expr *>(E));
    for (const VarDecl *V : CV.Vars)
      if (Seen.insert(V).second)
        Queue.push_back(V);
  };

  // Seed from every Expr that gets emitted at this launch site.
  enqueueFreeVars(R.Grid.X);
  enqueueFreeVars(R.Grid.Y);
  enqueueFreeVars(R.Grid.Z);
  enqueueFreeVars(R.Block.X);
  enqueueFreeVars(R.Block.Y);
  enqueueFreeVars(R.Block.Z);
  enqueueFreeVars(R.SharedMem);
  enqueueFreeVars(R.Stream);
  for (const Expr *A : R.Args)
    enqueueFreeVars(A);
  for (const auto &PC : R.PathCondition)
    enqueueFreeVars(PC.Cond);

  while (!Queue.empty()) {
    const VarDecl *V = Queue.front();
    Queue.pop_front();

    // File-scope `const` vars with an initialiser are stable for the
    // entire TU lifetime — emit straight from the init, no mutation
    // checks needed. (`const` at namespace scope rules out further
    // writes; address-taken risk only matters if someone casts away
    // const, which is UB.)
    if (V->isFileVarDecl() && V->getType().isConstQualified() &&
        V->hasInit()) {
      const Expr *InitExpr = V->getInit();
      LaunchRecord::ConstBinding B;
      B.Decl = V;
      B.Init = InitExpr;
      R.ConstBindings.push_back(B);
      enqueueFreeVars(InitExpr);
      continue;
    }

    if (!V->isLocalVarDecl())
      continue;
    if (V->getParentFunctionOrMethod() != R.HostFunction)
      continue;

    AddressTakenVisitor AT(V);
    AT.TraverseStmt(Body);
    if (AT.Found)
      continue;

    const Expr *InitExpr = nullptr;
    if (V->hasInit()) {
      InitExpr = V->getInit();
      if (!V->getType().isConstQualified()) {
        MutatedInRangeVisitor MV(V, V->getEndLoc(), R.Loc, SM);
        MV.TraverseStmt(Body);
        if (MV.Found)
          continue;
        // The forward scan above only sees writes between the
        // declaration and the launch in source order. A write that comes
        // *after* the launch textually but reaches it again via a loop
        // back-edge (the launch is inside the loop, V declared outside)
        // makes the initialiser hold on the first iteration only. Drop
        // the binding in that case — sound, and defers to the consumer.
        if (reassignedAcrossLoopBackEdge(V, R, Ctx))
          continue;
      }
    } else {
      // Assign-as-init: capture `int V; ... V = E;` when the assignment
      // is the only write to V in the host body and dominates the
      // launch by source order outside any loop.
      FindDefiningAssignmentVisitor FA(V);
      FA.TraverseStmt(Body);
      if (FA.OtherWrite || FA.SimpleAssigns.size() != 1)
        continue;
      BinaryOperator *BO = FA.SimpleAssigns.front();
      if (!SM.isBeforeInTranslationUnit(BO->getBeginLoc(), R.Loc))
        continue;
      if (isInsideLoop(BO, R.HostFunction, Ctx))
        continue;
      InitExpr = BO->getRHS();
    }

    LaunchRecord::ConstBinding B;
    B.Decl = V;
    B.Init = InitExpr;
    R.ConstBindings.push_back(B);

    // Walk the init for further DeclRefs — chained `int b = a; int a
    // = expr;` should surface bindings for both a and b.
    enqueueFreeVars(InitExpr);
  }

  // Source-order for stable JSON output.
  std::sort(R.ConstBindings.begin(), R.ConstBindings.end(),
            [&SM](const LaunchRecord::ConstBinding &A,
                  const LaunchRecord::ConstBinding &B) {
              return SM.isBeforeInTranslationUnit(A.Decl->getBeginLoc(),
                                                  B.Decl->getBeginLoc());
            });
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

    collectPathCondition(KCE, R.HostFunction, Ctx, R.PathCondition);
    collectConstBindings(R, Ctx);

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

    collectPathCondition(CE, R.HostFunction, Ctx, R.PathCondition);
    collectConstBindings(R, Ctx);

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
