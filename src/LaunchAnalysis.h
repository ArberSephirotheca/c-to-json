//===--- LaunchAnalysis.h - CUDA kernel-launch analysis ------------------===//
//
// Analysis for CUDA kernel-launch sites. Walks a TU and records every
// triple-bracket and runtime-API launch in a structured form, kept apart
// from emission: c-to-json turns each record into an AST-shaped
// LaunchParam node. It was written to serve two emitters -- the other was
// c-launch-params, a string-shaped v1 JSON tool since deleted -- so the
// split is wider than one consumer strictly needs.
//
//===----------------------------------------------------------------------===//

#ifndef C_TO_JSON_LAUNCH_ANALYSIS_H
#define C_TO_JSON_LAUNCH_ANALYSIS_H

#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/Expr.h"
#include "clang/Basic/SourceLocation.h"

#include <string>
#include <vector>

namespace cuda_launch {

// Per-axis dim3 state at a launch site. Each axis Expr* is either:
//   * a real source Expr (e.g. an IntegerLiteral, a DeclRefExpr) we tracked
//     to that axis via local-var resolution / field-store overlay, or
//   * null, meaning "no tracked expression". With Escaped=false this means
//     the axis defaults to 1 (per dim3's ctor); with Escaped=true the
//     emitter should produce a symbolic var.<axis> form.
struct Dim3Axes {
  const clang::Expr *X = nullptr;
  const clang::Expr *Y = nullptr;
  const clang::Expr *Z = nullptr;

  // True iff we recognised the value as a dim3 (whether via inline
  // construction or via a local var). False means the caller should fall
  // back to scalar treatment: x = the original Expr, y = z = 1.
  bool Resolved = false;

  // True iff the local var was potentially mutated via an external call
  // (passed by non-const reference, address-taken, etc.) before the
  // launch. Combined with axis = null, the emitter prefers a symbolic
  // var.<axis> over the misleading "1" default.
  bool Escaped = false;

  // Source name of the var. Populated when the dim3 was resolved through
  // a local var (Resolved=true and the path went through DeclRefExpr ->
  // VarDecl). Used by emitters for the symbolic form when Escaped.
  std::string VarName;

  // The original config-arg expression as it appeared in the launch.
  // Useful as a fallback when Resolved=false: emitters that want the
  // raw AST/string of the unresolvable dim3 can read it from here.
  const clang::Expr *Original = nullptr;
};

// One launch site.
struct LaunchRecord {
  enum class Form { TripleBracket, RuntimeAPI };
  Form LaunchForm = Form::TripleBracket;

  // For RuntimeAPI launches, the API function name
  // ("cudaLaunchKernel" / "cudaLaunchCooperativeKernel"). Empty for
  // triple-bracket launches.
  std::string LaunchAPI;

  // The resolved kernel callee. Always non-null for emitted records;
  // unresolved-callee launches go in LaunchAnalysisResult::Warnings
  // instead.
  const clang::FunctionDecl *Kernel = nullptr;

  // The enclosing host function (best-effort; lambda's operator() is
  // skipped in favour of the nearest named ancestor). May be null.
  const clang::FunctionDecl *HostFunction = nullptr;

  // The launch expression's begin loc, mapped to its expansion location
  // so macro-wrapped launches map to the use site.
  clang::SourceLocation Loc;

  Dim3Axes Grid;
  Dim3Axes Block;

  // SharedMem / Stream are the original config args. Null when not
  // present in the source. v1 emits "0" with value 0 in that case.
  const clang::Expr *SharedMem = nullptr;
  const clang::Expr *Stream = nullptr;

  // Kernel call args, in source order. For runtime-API launches whose
  // void** args[] aggregate isn't statically inspectable, this is empty
  // (the emitter is expected to surface that fact via a notes-style
  // field of its own choosing).
  std::vector<const clang::Expr *> Args;

  // Path condition — sound conjunction of guards that must hold when
  // the launch executes. Each conjunct is one Expr from an enclosing
  // if / while / for, or the case labels of an enclosing switch;
  // do/while is not contributed. The
  // emitter conjoins via synthetic && and wraps Negated entries in
  // a synthetic !. Only conjuncts that survive a conservative
  // freshness check land here — entries with potentially-mutated /
  // escaped / non-local free vars, function calls, or side-effect
  // operators are dropped.
  //
  // Kind discriminates the conjunct shape:
  //   * Plain: Cond is the literal source-level Expr (an if/while/for
  //     condition); Negated may be set for the else-branch case. Var
  //     and Bound are unused.
  //   * Ge / Le: synthetic compare conjunct derived from a monotone
  //     for-loop init. Cond is unused. The emitter writes a fresh
  //     BinaryOperator (`Var >= Bound` or `Var <= Bound`); Bound is
  //     the original for-init expression (e.g. the `0` in
  //     `for (int v = 0; ...; ++v)`).
  //   * Switch: Cond is the switch condition and Values the case-label
  //     values. Without Exclude the conjunct is `Cond == v` for some v
  //     (the labels control can enter by and fall through to the
  //     launch); with Exclude it is `Cond != v` for every v (the launch
  //     is reached from `default`, so it is every value except those
  //     whose case cannot reach it).
  struct PathConjunct {
    enum class Kind { Plain, Ge, Le, Switch };
    Kind K = Kind::Plain;
    const clang::Expr *Cond = nullptr;
    bool Negated = false;
    const clang::VarDecl *Var = nullptr;
    const clang::Expr *Bound = nullptr;
    std::vector<int64_t> Values;
    bool Exclude = false;
  };
  std::vector<PathConjunct> PathCondition;

  // Stable bindings reachable from this launch site. Each entry pairs a
  // VarDecl with an expression its value provably still equals when the
  // launch fires. `const` is one way to establish that, not the only one;
  // the name predates the other two. Three admissions, in the order the
  // collector tries them:
  //
  //   * A file-scope `const` VarDecl with an initialiser. Stable for the
  //     whole TU: `const` at namespace scope rules out further writes, and
  //     defeating it needs a const-cast, which is UB.
  //   * A host-local VarDecl with an initialiser. When it is `const` the
  //     initialiser stands; when it is not, it stands only if no write to
  //     the var reaches the launch — neither one between the declaration
  //     and the launch in source order, nor one that comes later
  //     textually but arrives again through a loop back-edge with the
  //     launch inside the loop.
  //   * A host-local VarDecl with no initialiser, bound instead to the
  //     right-hand side of its one defining assignment, when that
  //     assignment is the only write to the var, precedes the launch in
  //     source order, and sits outside any loop.
  //
  // A var whose address is taken anywhere in the host body is excluded
  // throughout: a pointer could write it out of sight of the scans above.
  //
  // The set is populated by BFS, seeded from every DeclRef appearing in
  // Grid / Block / Args / PathCondition, then extended by walking each
  // binding's own expression for further DeclRefs. Entries are sorted by
  // declaration order for stable output. Use sites are *not* rewritten —
  // identifiers stay intact in their original slots; downstream consumers
  // pick up the equality `name == init` from this list.
  struct ConstBinding {
    const clang::VarDecl *Decl = nullptr;
    const clang::Expr *Init = nullptr;
  };
  std::vector<ConstBinding> ConstBindings;
};

// One launch site we couldn't analyse to completion. Currently the only
// kind is "callee couldn't be resolved to a FunctionDecl" — function
// pointers, template parameters of function-pointer type, helper-wrapped
// launches, etc.
struct LaunchWarning {
  enum class Kind { UnresolvedKernelCallee };
  Kind Reason = Kind::UnresolvedKernelCallee;
  clang::SourceLocation Loc;
  const clang::FunctionDecl *HostFunction = nullptr;
  // Populated for runtime-API form ("cudaLaunchKernel" etc.). Empty for
  // triple-bracket launches.
  std::string API;
};

struct LaunchAnalysisResult {
  std::vector<LaunchRecord> Launches;
  std::vector<LaunchWarning> Warnings;
};

// Walk the TU's translation unit decl and analyse every launch site.
// Walks template instantiations so launches inside templated host
// functions resolve to concrete callees rather than dependent
// unresolved-lookups.
LaunchAnalysisResult analyzeLaunches(clang::ASTContext &Ctx);

} // namespace cuda_launch

#endif // C_TO_JSON_LAUNCH_ANALYSIS_H
