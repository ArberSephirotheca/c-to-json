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
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Basic/SourceLocation.h"
#include "clang/Basic/SourceManager.h"
#include "llvm/ADT/DenseSet.h"

#include <algorithm>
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

static bool isSwitchLabel(const Stmt *S) {
  return isa<CaseStmt>(S) || isa<DefaultStmt>(S);
}

// Whether leaving a switch body is unconditional once this statement runs.
// Only the obvious ones: a statement that merely might not return, such as a
// call to exit(), is not a barrier, and missing one only keeps a label that
// could not in fact reach the launch -- a weaker condition, never a wrong one.
static bool isSwitchBarrier(const Stmt *S) {
  return isa<BreakStmt>(S) || isa<ReturnStmt>(S) || isa<ContinueStmt>(S) ||
         isa<GotoStmt>(S) || isa<IndirectGotoStmt>(S) || isa<CXXThrowExpr>(S);
}

namespace {
// Finds what makes the label-order reading of a switch body unsound: a goto
// target, which lets control reach a statement from anywhere.
struct HasLabelStmtVisitor : RecursiveASTVisitor<HasLabelStmtVisitor> {
  bool Found = false;
  bool VisitLabelStmt(LabelStmt *) {
    Found = true;
    return false;
  }
};
} // namespace

// The conjunct a switch contributes to a launch in its body: the case labels
// control can enter the switch by and still reach the launch.
//
// The body is read as its sequence of top-level statements, each preceded by
// the labels written in front of it. Walking that sequence up to the one that
// holds the launch, a label opens an entry and a top-level barrier (break,
// return, ...) closes every entry opened so far; what is left open when the
// launch's statement is reached is the set of labels that fall through to it.
//
// That reading needs every label of the switch to sit at the top level, and
// gives up when one does not: a label nested inside a statement -- Duff's
// device puts one inside a loop -- is reachable in ways the order of the
// sequence does not show. It gives up on a goto target, on a GNU case range,
// and on a label whose value is not a known constant, as in a template
// pattern. Giving up contributes nothing, which is what a switch contributed
// before.
static bool switchConjunct(const SwitchStmt *SS, const Stmt *TopLevel,
                           ASTContext &Ctx,
                           LaunchRecord::PathConjunct &Out) {
  const Stmt *Body = SS->getBody();
  if (!Body || !SS->getCond())
    return false;

  HasLabelStmtVisitor HL;
  HL.TraverseStmt(const_cast<Stmt *>(Body));
  if (HL.Found)
    return false;

  llvm::SmallVector<const Stmt *, 16> Seq;
  if (const auto *CS = dyn_cast<CompoundStmt>(Body))
    Seq.append(CS->body_begin(), CS->body_end());
  else
    Seq.push_back(Body);

  unsigned TotalLabels = 0;
  for (const SwitchCase *C = SS->getSwitchCaseList(); C;
       C = C->getNextSwitchCase())
    ++TotalLabels;

  // Every case value, and the labels open when the launch's statement is
  // reached.
  std::vector<int64_t> All, Open;
  bool DefaultOpen = false, Found = false;
  unsigned Seen = 0;
  for (const Stmt *S : Seq) {
    const Stmt *Content = S;
    while (Content && isSwitchLabel(Content)) {
      ++Seen;
      if (const auto *CS = dyn_cast<CaseStmt>(Content)) {
        if (CS->caseStmtIsGNURange())
          return false;
        const Expr *LHS = CS->getLHS();
        if (!LHS || LHS->isValueDependent())
          return false;
        // `auto`: Optional before LLVM 16, std::optional from it.
        auto V = LHS->getIntegerConstantExpr(Ctx);
        if (!V || V->getBitWidth() > 64)
          return false;
        All.push_back(V->getExtValue());
        if (!Found)
          Open.push_back(V->getExtValue());
        Content = CS->getSubStmt();
      } else {
        if (!Found)
          DefaultOpen = true;
        Content = cast<DefaultStmt>(Content)->getSubStmt();
      }
    }
    if (S == TopLevel) {
      Found = true;
      continue;
    }
    if (!Found && Content && isSwitchBarrier(Content)) {
      Open.clear();
      DefaultOpen = false;
    }
  }
  if (!Found || Seen != TotalLabels)
    return false;

  Out.K = LaunchRecord::PathConjunct::Kind::Switch;
  Out.Cond = SS->getCond();
  if (DefaultOpen) {
    // Every value but those whose case cannot reach the launch.
    std::sort(Open.begin(), Open.end());
    for (int64_t V : All)
      if (!std::binary_search(Open.begin(), Open.end(), V))
        Out.Values.push_back(V);
    Out.Exclude = true;
  } else {
    Out.Values = std::move(Open);
  }
  // Nothing to say: reached from default with every case falling through, or
  // from no label at all (a statement before the first one is dead code).
  return !Out.Values.empty();
}

// Walk parents of Launch up to its host FunctionDecl, collecting one
// PathConjunct per enclosing if/while/for/switch. else-branches contribute a
// negated conjunct, a switch the case labels that reach the launch (see
// switchConjunct). do/while contributes nothing. Each conjunct passes
// through isSoundConjunct before being kept.
static void collectPathCondition(
    const Stmt *Launch, const FunctionDecl *Host, ASTContext &Ctx,
    std::vector<LaunchRecord::PathConjunct> &Out) {
  if (!Launch || !Host)
    return;
  const Stmt *Prev = Launch;
  // The statement below Prev on the way up. At a switch, Prev is its body and
  // this is the body's top-level statement that holds the launch.
  const Stmt *PrevPrev = nullptr;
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

    if (const auto *SS = P.get<SwitchStmt>()) {
      if (SS->getBody() == Prev) {
        const Stmt *TopLevel = isa<CompoundStmt>(Prev) ? PrevPrev : Prev;
        LaunchRecord::PathConjunct PC;
        if (TopLevel && switchConjunct(SS, TopLevel, Ctx, PC) &&
            isSoundConjunct(PC.Cond, Host, SS->getBody()->getBeginLoc(),
                            LaunchLoc, Ctx))
          Out.push_back(std::move(PC));
      }
      PrevPrev = Prev;
      Prev = SS;
      Parents = Ctx.getParents(*SS);
      continue;
    }
    if (const auto *IS = P.get<IfStmt>()) {
      bool InThen = (IS->getThen() == Prev);
      bool InElse = (IS->getElse() == Prev);
      if (InThen)
        recordCond(IS->getCond(), /*Negated=*/false,
                   IS->getThen()->getBeginLoc());
      else if (InElse)
        recordCond(IS->getCond(), /*Negated=*/true,
                   IS->getElse()->getBeginLoc());
      PrevPrev = Prev;
      Prev = IS;
      Parents = Ctx.getParents(*IS);
      continue;
    }
    if (const auto *WS = P.get<WhileStmt>()) {
      if (WS->getBody() == Prev)
        recordCond(WS->getCond(), /*Negated=*/false,
                   WS->getBody()->getBeginLoc());
      PrevPrev = Prev;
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
      PrevPrev = Prev;
      Prev = FS;
      Parents = Ctx.getParents(*FS);
      continue;
    }
    // do/while, switch, and any wrapping Stmt: skip without contributing.
    if (const auto *PS = P.get<Stmt>()) {
      PrevPrev = Prev;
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
// Launch-wrapper resolution
//
// Recovers launches routed through a helper whose only `<<<...>>>` calls a
// function-pointer *parameter* and reads its grid/block from a by-reference
// struct parameter, e.g. llama.cpp's `ggml_cuda_kernel_launch`. The launch
// is unresolvable at the chevron (callee is a parameter value), but the
// callee identity and the grid/block geometry are present one frame up, at
// each call site. We resolve the wrapper across that one frame and emit a
// normal LaunchRecord as if the launch sat at the call site.
// ---------------------------------------------------------------------------

// Collect every triple-bracket launch in a subtree.
class FindKernelCallsVisitor
    : public RecursiveASTVisitor<FindKernelCallsVisitor> {
public:
  llvm::SmallVector<const CUDAKernelCallExpr *, 2> Calls;
  bool VisitCUDAKernelCallExpr(CUDAKernelCallExpr *K) {
    Calls.push_back(K);
    return true;
  }
};

// A helper function recognised as a launch wrapper, plus the bindings the
// call site must supply: which parameter is the kernel, which is the config
// struct, and the struct fields the chevron reads for grid/block/shmem/stream.
struct WrapperInfo {
  const CUDAKernelCallExpr *KCE = nullptr;
  unsigned KernelParamIdx = 0;
  unsigned StructParamIdx = 0;
  const FieldDecl *GridField = nullptr;
  const FieldDecl *BlockField = nullptr;
  const FieldDecl *ShmemField = nullptr;
  const FieldDecl *StreamField = nullptr;
};

// Index of parameter P within FD, or false if P isn't one of FD's params.
static bool paramIndexOf(const FunctionDecl *FD, const ParmVarDecl *P,
                         unsigned &Idx) {
  for (unsigned I = 0, N = FD->getNumParams(); I < N; ++I)
    if (FD->getParamDecl(I) == P) {
      Idx = I;
      return true;
    }
  return false;
}

// If E (after peeling parens/implicit casts) is a DeclRefExpr to a
// ParmVarDecl, return it; else null.
static const ParmVarDecl *asParmRef(const Expr *E) {
  E = peel(E);
  if (!E)
    return nullptr;
  if (const auto *DRE = dyn_cast<DeclRefExpr>(E))
    return dyn_cast<ParmVarDecl>(DRE->getDecl());
  return nullptr;
}

// If E resolves to `param.field` where `param` is one of W's parameters,
// return the field and record the parameter; else null. Peels the usual
// dim3 copy-wrapper layers so a materialised `dim3(param.block_nums)` copy
// still exposes the underlying member access.
static const FieldDecl *memberOnParamOf(const Expr *E, const FunctionDecl *W,
                                        const ParmVarDecl *&OutParm) {
  for (int Steps = 0; E && Steps < 16; ++Steps) {
    E = E->IgnoreParenImpCasts();
    if (const auto *EWC = dyn_cast<ExprWithCleanups>(E)) {
      E = EWC->getSubExpr();
      continue;
    }
    if (const auto *MTE = dyn_cast<MaterializeTemporaryExpr>(E)) {
      E = MTE->getSubExpr();
      continue;
    }
    if (const auto *ECE = dyn_cast<ExplicitCastExpr>(E)) {
      E = ECE->getSubExpr();
      continue;
    }
    if (const auto *CCE = dyn_cast<CXXConstructExpr>(E)) {
      const CXXConstructorDecl *C = CCE->getConstructor();
      if (C && (C->isCopyConstructor() || C->isMoveConstructor()) &&
          CCE->getNumArgs() == 1) {
        E = CCE->getArg(0);
        continue;
      }
      return nullptr;
    }
    break;
  }
  const auto *ME = dyn_cast_or_null<MemberExpr>(E);
  if (!ME)
    return nullptr;
  const ParmVarDecl *P = asParmRef(ME->getBase());
  if (!P || P->getDeclContext() != W)
    return nullptr;
  const auto *FD = dyn_cast<FieldDecl>(ME->getMemberDecl());
  if (!FD)
    return nullptr;
  OutParm = P;
  return FD;
}

// Recognise W as a launch wrapper: a function-template instantiation whose
// body holds exactly one `<<<...>>>`, whose callee is a function-pointer
// parameter, and whose grid/block config args are member reads on a single
// by-reference struct parameter. On success fill Out and return true.
static bool matchLaunchWrapper(const FunctionDecl *W, WrapperInfo &Out) {
  if (!W || !W->getPrimaryTemplate())
    return false;
  const Stmt *Body = W->getBody();
  if (!Body)
    return false;

  FindKernelCallsVisitor FK;
  FK.TraverseStmt(const_cast<Stmt *>(Body));
  if (FK.Calls.size() != 1)
    return false;
  const CUDAKernelCallExpr *K = FK.Calls.front();

  // Callee must be a function-pointer parameter of W.
  const ParmVarDecl *KernelP = asParmRef(K->getCallee());
  if (!KernelP || KernelP->getDeclContext() != W)
    return false;
  unsigned KIdx;
  if (!paramIndexOf(W, KernelP, KIdx))
    return false;

  const CallExpr *Cfg = K->getConfig();
  if (!Cfg || Cfg->getNumArgs() < 2)
    return false;

  const ParmVarDecl *GP = nullptr, *BP = nullptr;
  const FieldDecl *GF = memberOnParamOf(Cfg->getArg(0), W, GP);
  const FieldDecl *BF = memberOnParamOf(Cfg->getArg(1), W, BP);
  if (!GF || !BF || GP != BP)
    return false;
  unsigned SIdx;
  if (!paramIndexOf(W, GP, SIdx) || SIdx == KIdx)
    return false;

  Out.KCE = K;
  Out.KernelParamIdx = KIdx;
  Out.StructParamIdx = SIdx;
  Out.GridField = GF;
  Out.BlockField = BF;
  const ParmVarDecl *SP = nullptr;
  if (Cfg->getNumArgs() > 2)
    if (const FieldDecl *F = memberOnParamOf(Cfg->getArg(2), W, SP))
      if (SP == GP)
        Out.ShmemField = F;
  if (Cfg->getNumArgs() > 3)
    if (const FieldDecl *F = memberOnParamOf(Cfg->getArg(3), W, SP))
      if (SP == GP)
        Out.StreamField = F;
  return true;
}

// True if the struct local V may be mutated in [FromLoc, ToLoc) through one
// of its members or a non-const method: `V.f = ...`, `V.f OP= ...`,
// `++V.f`, `V = other` / `V OP= ...` (operator call), or `V.method()` on a
// non-const method. Complements AddressTakenVisitor (pointer escape) and
// MutatedInRangeVisitor (whole-var writes / by-non-const-ref passing); the
// three together bound every reachable mutation of a non-const struct local,
// so following its initialiser to recover the launch geometry stays sound.
class StructMemberMutatedVisitor
    : public RecursiveASTVisitor<StructMemberMutatedVisitor> {
public:
  StructMemberMutatedVisitor(const VarDecl *V, SourceLocation FromLoc,
                             SourceLocation ToLoc, const SourceManager &SM)
      : V(V), FromLoc(FromLoc), ToLoc(ToLoc), SM(SM) {}
  bool Found = false;

  bool VisitBinaryOperator(BinaryOperator *BO) {
    if (!BO->isAssignmentOp() && !BO->isCompoundAssignmentOp())
      return true;
    if (inRange(BO->getBeginLoc()) && baseIsOurVar(BO->getLHS()))
      return Found = true, false;
    return true;
  }
  bool VisitUnaryOperator(UnaryOperator *UO) {
    if (!UO->isIncrementDecrementOp())
      return true;
    if (inRange(UO->getBeginLoc()) && baseIsOurVar(UO->getSubExpr()))
      return Found = true, false;
    return true;
  }
  bool VisitCXXOperatorCallExpr(CXXOperatorCallExpr *OCE) {
    if (!inRange(OCE->getBeginLoc()) || OCE->getNumArgs() == 0)
      return true;
    // The object/first operand is arg 0 (possibly `V.field`, whose write
    // still mutates V). It's mutated iff the operator is a non-const member
    // (operator= / operator+= / ... are all non-const) or a non-member
    // operator taking that operand by non-const reference.
    if (!baseIsOurVar(OCE->getArg(0)))
      return true;
    const FunctionDecl *FD = OCE->getDirectCallee();
    if (const auto *MD = dyn_cast_or_null<CXXMethodDecl>(FD))
      return MD->isConst() ? true : (Found = true, false);
    if (FD && FD->getNumParams() >= 1) {
      QualType PT = FD->getParamDecl(0)->getType();
      if (PT->isReferenceType() && !PT.getNonReferenceType().isConstQualified())
        return Found = true, false;
      return true;
    }
    return Found = true, false; // unknown callee: be conservative
  }
  bool VisitCXXMemberCallExpr(CXXMemberCallExpr *MCE) {
    if (!inRange(MCE->getBeginLoc()))
      return true;
    if (!baseIsOurVar(MCE->getImplicitObjectArgument()))
      return true;
    const CXXMethodDecl *MD = MCE->getMethodDecl();
    if (!MD || !MD->isConst())
      return Found = true, false;
    return true;
  }

private:
  bool inRange(SourceLocation L) const {
    return !SM.isBeforeInTranslationUnit(L, FromLoc) &&
           SM.isBeforeInTranslationUnit(L, ToLoc);
  }
  // Peel `V.a.b` member chains (and a bare `V`) to the base, then compare
  // to V.
  bool baseIsOurVar(const Expr *E) const {
    if (!E)
      return false;
    E = E->IgnoreParenImpCasts();
    while (const auto *ME = dyn_cast<MemberExpr>(E))
      E = ME->getBase()->IgnoreParenImpCasts();
    if (const auto *DRE = dyn_cast<DeclRefExpr>(E))
      return DRE->getDecl() == V;
    return false;
  }
  const VarDecl *V;
  SourceLocation FromLoc, ToLoc;
  const SourceManager &SM;
};

// Resolve a call-site struct-value expression to the CXXConstructExpr that
// built it: peel wrappers, and follow a local var back to its initialiser.
// Following a local's initialiser is sound only if the value can't have
// changed before the launch call. `const` guarantees that outright; for a
// non-const local we require it to be host-local, never address-taken, and
// unwritten between its declaration and the call — the same freshness rules
// collectConstBindings applies (llama.cpp's fattn path uses a non-const
// `launch_params` built immediately before the call).
static const CXXConstructExpr *
resolveCallSiteStructCtor(const Expr *E, const FunctionDecl *Host,
                          SourceLocation LaunchLoc, ASTContext &Ctx) {
  for (int Steps = 0; E && Steps < 32; ++Steps) {
    E = E->IgnoreParenImpCasts();
    if (const auto *EWC = dyn_cast<ExprWithCleanups>(E)) {
      E = EWC->getSubExpr();
      continue;
    }
    if (const auto *MTE = dyn_cast<MaterializeTemporaryExpr>(E)) {
      E = MTE->getSubExpr();
      continue;
    }
    if (const auto *ECE = dyn_cast<ExplicitCastExpr>(E)) {
      E = ECE->getSubExpr();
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
    if (const auto *DRE = dyn_cast<DeclRefExpr>(E)) {
      const auto *VD = dyn_cast<VarDecl>(DRE->getDecl());
      if (!VD || !VD->isLocalVarDecl() || !VD->hasInit())
        return nullptr;
      if (!VD->getType().isConstQualified()) {
        if (!Host || !Host->getBody() ||
            VD->getParentFunctionOrMethod() != Host)
          return nullptr;
        Stmt *Body = Host->getBody();
        AddressTakenVisitor AT(VD);
        AT.TraverseStmt(Body);
        if (AT.Found)
          return nullptr;
        const SourceManager &SM = Ctx.getSourceManager();
        MutatedInRangeVisitor MV(VD, VD->getEndLoc(), LaunchLoc, SM);
        MV.TraverseStmt(Body);
        if (MV.Found)
          return nullptr;
        StructMemberMutatedVisitor SM2(VD, VD->getEndLoc(), LaunchLoc, SM);
        SM2.TraverseStmt(Body);
        if (SM2.Found)
          return nullptr;
      }
      E = VD->getInit();
      continue;
    }
    return nullptr;
  }
  return nullptr;
}

// For a struct built by CCE, resolve `.<F>` to the concrete call-site
// expression by following the constructor's member-init-list, but only when
// the member-init is a pure pass-through of a constructor parameter
// (`member(param)`, possibly with a cast/copy). Returns the corresponding
// ctor call argument, or null for a computed member-init we can't thread.
static const Expr *resolveFieldToCtorArg(const CXXConstructExpr *CCE,
                                         const FieldDecl *F) {
  if (!CCE || !F)
    return nullptr;
  const CXXConstructorDecl *Ctor = CCE->getConstructor();
  if (!Ctor)
    return nullptr;
  for (const CXXCtorInitializer *CI : Ctor->inits()) {
    if (!CI->isMemberInitializer() || CI->getMember() != F)
      continue;
    const Expr *Init = CI->getInit();
    for (int Steps = 0; Init && Steps < 16; ++Steps) {
      Init = Init->IgnoreParenImpCasts();
      if (const auto *EWC = dyn_cast<ExprWithCleanups>(Init)) {
        Init = EWC->getSubExpr();
        continue;
      }
      if (const auto *MTE = dyn_cast<MaterializeTemporaryExpr>(Init)) {
        Init = MTE->getSubExpr();
        continue;
      }
      if (const auto *ECE = dyn_cast<ExplicitCastExpr>(Init)) {
        Init = ECE->getSubExpr();
        continue;
      }
      if (const auto *C2 = dyn_cast<CXXConstructExpr>(Init)) {
        const CXXConstructorDecl *CC = C2->getConstructor();
        if (CC && (CC->isCopyConstructor() || CC->isMoveConstructor()) &&
            C2->getNumArgs() == 1) {
          Init = C2->getArg(0);
          continue;
        }
        break;
      }
      break;
    }
    const auto *DRE = dyn_cast_or_null<DeclRefExpr>(
        Init ? Init->IgnoreParenImpCasts() : nullptr);
    if (!DRE)
      return nullptr;
    const auto *PV = dyn_cast<ParmVarDecl>(DRE->getDecl());
    if (!PV || PV->getDeclContext() != Ctor)
      return nullptr;
    unsigned Idx;
    if (!paramIndexOf(Ctor, PV, Idx) || Idx >= CCE->getNumArgs())
      return nullptr;
    return CCE->getArg(Idx);
  }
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
      // A `<<<...>>>` whose callee is a function-pointer parameter is the
      // body of a launch wrapper; its launches are recovered at the
      // wrapper's call sites (handleLaunchWrapperCall). Suppress the
      // redundant warning here, but only for a recognised wrapper — a
      // genuine function-pointer launch we can't thread still warns.
      const FunctionDecl *Host = findHostFunction(KCE, Ctx);
      WrapperInfo WI;
      if (Host && matchLaunchWrapper(Host, WI) && WI.KCE == KCE)
        return true;

      LaunchWarning W;
      W.Reason = LaunchWarning::Kind::UnresolvedKernelCallee;
      W.Loc = KCE->getBeginLoc();
      W.HostFunction = Host;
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

    // Launch-wrapper indirection: a call to a helper whose single
    // `<<<...>>>` routes through a function-pointer parameter, reading its
    // geometry from a by-reference struct parameter. Recover the launch at
    // this call site.
    WrapperInfo WI;
    if (matchLaunchWrapper(Callee, WI)) {
      handleLaunchWrapperCall(CE, WI);
      return true;
    }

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
  // Synthesise a resolved launch at a call site `W(kernel, launch_params,
  // args...)` of a recognised launch wrapper. Binds the template-parameter
  // callee to the concrete kernel argument and the by-reference struct
  // parameter to the value constructed at the call site, then resolves
  // geometry/args exactly as a literal launch at the call site would.
  void handleLaunchWrapperCall(const CallExpr *CE, const WrapperInfo &WI) {
    const FunctionDecl *Host = findHostFunction(CE, Ctx);

    auto warn = [&] {
      LaunchWarning W;
      W.Reason = LaunchWarning::Kind::UnresolvedKernelCallee;
      W.Loc = CE->getBeginLoc();
      W.HostFunction = Host;
      Warnings.push_back(std::move(W));
    };

    // Callee: the concrete function passed for the function-pointer param.
    const FunctionDecl *Kernel = nullptr;
    if (WI.KernelParamIdx < CE->getNumArgs())
      Kernel = resolveLaunchKernelTarget(CE->getArg(WI.KernelParamIdx));
    if (!Kernel)
      return warn();

    // Geometry: the struct value built at the call site, read through the
    // ctor's member-init-list.
    const CXXConstructExpr *Ctor = nullptr;
    if (WI.StructParamIdx < CE->getNumArgs())
      Ctor = resolveCallSiteStructCtor(CE->getArg(WI.StructParamIdx), Host,
                                       CE->getBeginLoc(), Ctx);
    const Expr *GridE = Ctor ? resolveFieldToCtorArg(Ctor, WI.GridField)
                             : nullptr;
    const Expr *BlockE = Ctor ? resolveFieldToCtorArg(Ctor, WI.BlockField)
                              : nullptr;
    if (!GridE || !BlockE)
      return warn();

    LaunchRecord R;
    R.LaunchForm = LaunchRecord::Form::TripleBracket;
    R.Kernel = Kernel;
    R.HostFunction = Host;
    R.Loc = CE->getBeginLoc();

    SourceLocation LaunchLoc = CE->getBeginLoc();
    R.Grid = resolveDim3(GridE, LaunchLoc, Ctx);
    R.Block = resolveDim3(BlockE, LaunchLoc, Ctx);
    if (WI.ShmemField)
      R.SharedMem = resolveFieldToCtorArg(Ctor, WI.ShmemField);
    if (WI.StreamField)
      R.Stream = resolveFieldToCtorArg(Ctor, WI.StreamField);

    // Forwarded args: every call argument except the kernel and struct.
    for (unsigned I = 0, N = CE->getNumArgs(); I < N; ++I) {
      if (I == WI.KernelParamIdx || I == WI.StructParamIdx)
        continue;
      R.Args.push_back(CE->getArg(I));
    }

    collectPathCondition(CE, R.HostFunction, Ctx, R.PathCondition);
    collectConstBindings(R, Ctx);

    Launches.push_back(std::move(R));
  }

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
