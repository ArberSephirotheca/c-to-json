//===--- JSONNodeDumper.h - Printing of AST nodes to JSON -----------------===//
//
//                     The LLVM Compiler Infrastructure
//
// This file is distributed under the University of Illinois Open Source
// License. See LICENSE.TXT for details.
//
//===----------------------------------------------------------------------===//
//
// This file implements AST dumping of components of individual AST nodes to
// a JSON.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_AST_JSONNODEDUMPER_H
#define LLVM_CLANG_AST_JSONNODEDUMPER_H

#include "clang/AST/ASTContext.h"
#include "clang/AST/ASTNodeTraverser.h"
#include "clang/AST/ASTDumperUtils.h"
#include "clang/AST/AttrVisitor.h"
#include "clang/AST/CommentCommandTraits.h"
#include "clang/AST/CommentVisitor.h"
#include "clang/AST/ExprCXX.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/Support/JSON.h"

#include "JsonBackend.h"
#include "LaunchAnalysis.h"
#include "OutputBackend.h"

namespace clang {
inline namespace c2j_dumper {

struct SerializationOptions {
  SerializationOptions ()
      : PrintId(false), LaunchParams(false), InlineCtorFields(false) {}

  SerializationOptions(const SerializationOptions &other)
      : PrintId(other.PrintId), LaunchParams(other.LaunchParams),
        InlineCtorFields(other.InlineCtorFields) {}
  SerializationOptions& operator=(const SerializationOptions &other) {
    if (this != &other) {
      PrintId = other.PrintId;
      LaunchParams = other.LaunchParams;
      InlineCtorFields = other.InlineCtorFields;
    }
    return *this;
  }

  bool PrintId;
  // Opt-in: when true, emit one {"kind": "LaunchParam", ...} entry per CUDA
  // launch site (and matching warnings) into TU.inner[]. Off by default
  // because the analysis is CUDA-specific and adds material output.
  bool LaunchParams;
  // Opt-in: when true, `obj.field` references inside launch-arg / dim
  // expressions are resolved through the struct's CXXConstructExpr
  // initialiser and its constructor's member-init-list. Off by default
  // because the added precision can dramatically slow downstream SMT
  // tooling (faial-drf) on launches where the struct's fields propagate
  // into a large kernel address expression — the existing
  // `const_bindings` entry for the struct itself still surfaces the
  // raw CXXConstructExpr regardless.
  bool InlineCtorFields;
};

// Dumps AST nodes via a pluggable OutputBackend. The class is named for
// historical reasons; despite the name it is now backend-agnostic and can
// drive a JsonBackend, CborBackend, or any other future implementation.
class JSONNodeDumper
    : public OutputStreamer,
      public ConstAttrVisitor<JSONNodeDumper>,
      public comments::ConstCommentVisitor<JSONNodeDumper, void,
                                           const comments::FullComment *>,
      public ConstTemplateArgumentVisitor<JSONNodeDumper>,
      public ConstStmtVisitor<JSONNodeDumper>,
      public TypeVisitor<JSONNodeDumper>,
      public ConstDeclVisitor<JSONNodeDumper> {
  friend class JSONDumper;

private:
  const SourceManager *SM;
  const ASTContext *Context;
  PrintingPolicy PrintPolicy;
  const comments::CommandTraits *Traits;
  StringRef LastLocFilename;
  unsigned LastLocLine;
  const SerializationOptions Opts;

  // Whole-TU global-mutability analysis, computed lazily on the first
  // file-scope VarDecl and cached: the set of file-scope variables that
  // have at least one reference we cannot prove is a pure read (see
  // feat.md). `isGlobalMutated` triggers the computation and queries it.
  llvm::DenseSet<const VarDecl *> MutatedGlobals;
  bool MutatedGlobalsComputed = false;
  bool isGlobalMutated(const VarDecl *VD);

  // Whether this dumper is responsible for an argument's contents.
  //
  // An expression or pack template argument has contents, and which of us
  // writes them depends on who is driving. On the paths this dumper reaches
  // by itself -- a structured `templateArgs` list, a parameter's `defaultArg`,
  // an `explicitTemplateArgs` list -- nothing else will look at the argument,
  // so VisitExpressionTemplateArgument and VisitPackTemplateArgument have to
  // write them. Set the flag with writeTemplateArgument, which is what marks
  // those paths.
  //
  // When the traverser is driving it walks into the same contents itself and
  // emits them as the node's `inner` array. Writing them here as well put
  // `inner` on the node twice, once as an object holding just the top node
  // and once as an array holding its whole subtree. A JSON text keeps both
  // and readers disagreed about which they saw: an assoc-list parser answers
  // with the first, a parser building a map answers with the last.
  bool WriteArgumentContents = false;

  using InnerAttrVisitor = ConstAttrVisitor<JSONNodeDumper>;
  using InnerCommentVisitor =
      comments::ConstCommentVisitor<JSONNodeDumper, void,
                                    const comments::FullComment *>;
  using InnerTemplateArgVisitor = ConstTemplateArgumentVisitor<JSONNodeDumper>;
  using InnerStmtVisitor = ConstStmtVisitor<JSONNodeDumper>;
  using InnerTypeVisitor = TypeVisitor<JSONNodeDumper>;
  using InnerDeclVisitor = ConstDeclVisitor<JSONNodeDumper>;

  void attributeOnlyIfTrue(StringRef Key, bool Value) {
    // Routes through the abstract backend so all 90+ call sites convert
    // without per-site edits. JsonBackend forwards to JOS, so JSON output
    // is byte-identical; CBOR backends will receive the same semantic call.
    if (Value)
      OB.attribute(Key, Value);
  }

  // Emits a "<Key>": <type> attribute via the abstract backend.
  //
  // With Desugar -- every caller but two -- the type is emitted as a
  // structure rather than as a spelling, by writeStructuredType below: a
  // consumer reads what the type IS, and never parses what it prints as.
  // The spelled form made a type's identity depend on how it was written:
  // `Key<2U>` as written and `Key<2>` canonical are one specialisation, and
  // neither matches the `templateArgs` on its declaration, which say the
  // integral value 2.
  //
  // Without Desugar the type is its spelling, a bare string. The two callers
  // that pass false are a type node's own `type`, where the node it sits on
  // already says everything structurally, and a function's `canonicalType`,
  // which consumers compare as text and never take apart.
  void writeQualType(llvm::StringRef Key, QualType QT, bool Desugar = true);

  // The structured form of a type, as writeQualType emits it.
  //
  // The shape, per clang Type class:
  //   BuiltinType          name                  (bare string when unqualified)
  //   PointerType          pointee
  //   L/RValueReferenceType pointee              (clang's own accessor name
  //                                               for all three)
  //   ConstantArrayType    elementType, size
  //   IncompleteArrayType  elementType
  //   Dependent/VariableArrayType
  //                        elementType, and sizeExpr when the extent is a
  //                        reference to a non-type template parameter,
  //                        else sizeSpelling (text, and named to say so)
  //   Record/EnumType      name, qualifier, qualifierParts, templateArgs,
  //                        and under PrintId id plus definitionId when the
  //                        declaration the type names is not the definition
  //   TypedefType          name, desugared
  //   TemplateTypeParmType name, depth, index, isPack
  //   TemplateSpecializationType (dependent only)
  //                        templateName, templateArgs
  //   InjectedClassNameType desugared
  //   DependentNameType    qualifier, name
  //   anything else        kind and qualType alone -- "unmodelled", which a
  //                        consumer tells apart from a builtin by the kind
  //
  // Sugar that resolves is folded away rather than chained: the object
  // reports the type the sugar means, and `qualType` keeps the spelling as
  // written, so `Key<2U> *` arrives as a pointer to the RecordType of the
  // specialisation without the TemplateSpecializationType in between. A
  // TypedefType is the exception and is kept, because consumers key on
  // typedef names -- the CUDA vector types among them. Nothing dependent can
  // fold, having nothing to fold to.
  void writeTypeQualifiers(QualType QT);
  void writeStructuredType(llvm::StringRef Key, QualType QT);
  void writeStructuredTypeValue(QualType QT);
  void writeStructuredTypeBody(QualType QT);

  // Emits "canonicalType": <type> for a function declaration, beside the
  // "type" its caller has already written.
  //
  // A consumer that reads several sources in one invocation identifies a
  // function by (name, printed type): declaration ids are per-tree
  // allocations, so a declaration reached through a shared header gets a
  // fresh id in every input's tree and cannot tie a call in one file to a
  // definition in another. The printed type as written is too fine-grained
  // for that job. `void k(int *)` and `void k(int *__restrict__)`, or
  // `void f(unsigned long)` and `void f(size_t)`, are one function each --
  // clang joins them into a single redeclaration chain without a
  // diagnostic -- yet they print differently. The canonical type is what
  // clang's own comparison uses: it resolves typedefs and drops the
  // top-level parameter qualifiers that function-type formation deletes,
  // while keeping the qualifiers whose position makes them significant
  // (`int *__restrict *` stays distinct from `int **`).
  //
  // Emitted unconditionally, and as a separate field rather than by
  // canonicalising "type", because a consumer also reads the as-written
  // parameter types for what they say beyond identity.
  void writeCanonicalFunctionType(const FunctionDecl *FD);

  // Which spelling of the enclosing scopes to write. They differ only on
  // scopes that a type name cannot mention, and the two consumers want
  // opposite answers there.
  enum class ScopeSpelling {
    // As NamedDecl::printNestedNameSpecifier spells them: every enclosing
    // named scope. What a function wants, since a function is matched
    // against other *declarations* of itself, and dropping a scope there
    // would merge declarations the language keeps apart.
    Name,
    // As TypePrinter spells them when it prints the type: the scopes that
    // have to be written to name the entity, and no others. What a record
    // wants, since a record is found by matching this against the spelling
    // of a type. Three scopes are dropped that Name keeps -- an anonymous
    // namespace, an inline namespace redundant for the name, and anything
    // outside an enclosing function -- because a type name mentions none of
    // them, and a key that carries them matches nothing.
    Type,
  };

  // Emits "<Key>": [ {kind: TemplateArgument, argKind: ..., ...}, ... ] --
  // one object per template argument, in the shape Visit(TemplateArgument)
  // writes. Every producer of an argument list goes through here so the
  // shape stays one shape.
  //
  // The list is the one clang resolved, not the one the source wrote: an
  // argument left to its default is present, spelled out. That is the point
  // of reading these rather than the printed form, where the same type
  // reaches a consumer as both `Acc<float, 1, P, long>` and `Acc<float, 1,
  // P>` depending on whether the fourth argument was written -- two strings
  // that no amount of string handling makes equal, because neither carries
  // the fact that `long` is the default. Here they are one list.
  // Write one template argument, its contents included. Use this wherever
  // this dumper is the only thing that will look at the argument; see
  // WriteArgumentContents.
  void writeTemplateArgument(const TemplateArgument &TA, SourceRange R = {},
                             const Decl *From = nullptr, StringRef Label = {});
  void writeTemplateArgs(ArrayRef<TemplateArgument> Args,
                         StringRef Key = "templateArgs");

  // Emits one entry of "qualifierParts": the component's own name, plus its
  // template arguments when it is a class template specialisation.
  void writeQualifierPart(const DeclContext *DC);

  // Emits "qualifier": [<outermost>, ..., <innermost>] for a function or
  // record declaration -- its enclosing named scopes. Omitted, rather than
  // emitted empty, at translation-unit scope, which is the common case;
  // absence means the same thing as [].
  //
  // A consumer's other route to a declaration's namespaces is to descend the
  // dump appending each NamespaceDecl it passes through, which reads the
  // *lexical* nesting. C++ lets lexical and semantic scope differ: a
  // definition written out of line with a qualified name,
  // `__global__ void N::k(int *)` or `struct Outer::Inner { ... }`, sits at
  // the top level of the dump while belonging to N, resp. Outer. The
  // reconstruction credits it with no scope, so it stops matching the
  // declaration it defines, and a call to it is left with no visible body.
  // Nothing else in the node records the difference: there is no
  // parentDeclContextId, and `name` is deliberately left unqualified because
  // consumers key on it.
  //
  // Computed from the semantic DeclContext, so both spellings of a
  // definition agree -- that is the whole point of the field. A
  // LinkageSpecDecl (`extern "C"`) is not a NamedDecl and so contributes
  // nothing, which is right: it changes linkage, not the qualified name.
  // Each component is spelled as clang's own
  // NamedDecl::printNestedNameSpecifier spells it, so an anonymous
  // namespace reads "(anonymous namespace)" and a class template
  // specialisation carries its arguments -- without those, C<int>::f and
  // C<float>::f would collide, since they share a name and a canonical
  // type, as would the records Tpl<int>::Inner and Tpl<float>::Inner.
  //
  // Under ScopeSpelling::Type, joining the array with "::" and appending
  // `name` reproduces the string clang prints for the record's type, for
  // every record. That is what lets a consumer match a parameter of type
  // `a::S` against the declaration of S in namespace a by comparing one
  // string, rather than splitting a qualified spelling on "::" -- a split
  // that breaks on the first template argument containing one. The property
  // is asserted directly, over every shape in the fixture, by
  // tests/records/test_record_qualifier.py.
  //
  // Emitted beside it, and only when it is, "qualifierParts" gives the same
  // scopes structurally: same length, same order, one object per component,
  // `{name}` or `{name, templateArgs}`. The printed array cannot be taken
  // apart by a consumer that wants the template a component specialises,
  // since cutting at the first `<` turns `Tpl<int>::In` into `Tpl`, a
  // different type, and cutting correctly means matching brackets. Both are
  // written because the printed spelling is the one that joins back into a
  // type spelling, above; reading the structure is a choice, not a
  // migration.
  void writeQualifier(const Decl *D, ScopeSpelling Spelling);

  // Emits a "<Key>": { ... bare-decl-ref fields ... } attribute via the
  // abstract backend. Wraps writeBareDeclRef inside an attributeObject;
  // mirrors createBareDeclRef byte-for-byte for the JSON backend.
  void writeBareDeclRefAsAttribute(llvm::StringRef Key, const Decl *D);

  // Emits a QualType as a bare value, for use inside arrays where there is
  // no enclosing key. Counterpart of writeQualType.
  void writeQualTypeValue(QualType QT, bool Desugar = true);

  // Emits a bare-decl-ref as a bare object value (for use inside arrays).
  // Counterpart of writeBareDeclRefAsAttribute.
  void writeBareDeclRefValue(const Decl *D);

  // Emits a CXXBaseSpecifier as a bare object value (for use inside arrays).
  // Mirrors createCXXBaseSpecifier byte-for-byte for the JSON backend.
  void writeCXXBaseSpecifierValue(const CXXBaseSpecifier &BS);

  // Emits a "<Key>": { ... C++ record definition fields ... } via the
  // abstract backend. Mirrors createCXXRecordDefinitionData (and its six
  // file-static sub-helpers) byte-for-byte for the JSON backend.
  void writeCXXRecordDefinitionData(llvm::StringRef Key,
                                    const CXXRecordDecl *RD);

  // Writes the attributes of a SourceLocation object without.
  void writeBareSourceLocation(SourceLocation Loc);

  // Writes the attributes of a SourceLocation to JSON based on its presumed
  // spelling location. If the given location represents a macro invocation,
  // this outputs two sub-objects: one for the spelling and one for the
  // expansion location.
  void writeSourceLocation(SourceLocation Loc);
  void writeSourceRange(SourceRange R);
  std::string createPointerRepresentation(const void *Ptr);
  void writeBareDeclRef(const Decl *D);
  std::string createAccessSpecifier(AccessSpecifier AS);

  StringRef getCommentCommandName(unsigned CommandID) const;

public:
  // ShareStreamWith, when non-null, makes this dumper write into the node
  // tree that dumper is building rather than starting one of its own; see
  // OutputStreamer's sharing constructor.
  JSONNodeDumper(OutputBackend &OB,
                               const SourceManager *SM,
                               const PrintingPolicy &PrintPolicy,
                               const comments::CommandTraits *Traits,
                               const SerializationOptions &Opts,
                               OutputStreamer *ShareStreamWith = nullptr)
      : OutputStreamer(OB, ShareStreamWith),
        SM(SM), PrintPolicy(PrintPolicy),
        Traits(Traits), LastLocLine(0), Opts(Opts) {}


  // Write a JSON attribute called id
  void dumpId(const void *Ptr);

  void Visit(const Attr *A);
  void Visit(const Stmt *Node);
  void Visit(const Type *T);
  void Visit(QualType T);
  void Visit(const Decl *D);
#if LLVM_VERSION_MAJOR >= 19
  void Visit(TypeLoc TL);
#endif

  void Visit(const comments::Comment *C, const comments::FullComment *FC);
  void Visit(const TemplateArgument &TA, SourceRange R = {},
             const Decl *From = nullptr, StringRef Label = {});
  void Visit(const CXXCtorInitializer *Init);
#if LLVM_VERSION_MAJOR >= 19
  void Visit(const OpenACCClause *C);
#endif
  void Visit(const OMPClause *C);
  void Visit(const BlockDecl::Capture &C);
  void Visit(const GenericSelectionExpr::ConstAssociation &A);
  void Visit(const concepts::Requirement *R);

  void VisitTypedefType(const TypedefType *TT);
  void VisitFunctionType(const FunctionType *T);
  void VisitFunctionProtoType(const FunctionProtoType *T);
  void VisitRValueReferenceType(const ReferenceType *RT);
  void VisitArrayType(const ArrayType *AT);
  void VisitConstantArrayType(const ConstantArrayType *CAT);
  void VisitDependentSizedExtVectorType(const DependentSizedExtVectorType *VT);
  void VisitVectorType(const VectorType *VT);
  void VisitUnresolvedUsingType(const UnresolvedUsingType *UUT);
  void VisitUnaryTransformType(const UnaryTransformType *UTT);
  void VisitTagType(const TagType *TT);
  void VisitTemplateTypeParmType(const TemplateTypeParmType *TTPT);
  void VisitAutoType(const AutoType *AT);
  void VisitTemplateSpecializationType(const TemplateSpecializationType *TST);
  void VisitInjectedClassNameType(const InjectedClassNameType *ICNT);
  void VisitObjCInterfaceType(const ObjCInterfaceType *OIT);
  void VisitPackExpansionType(const PackExpansionType *PET);
#if LLVM_VERSION_MAJOR < 22
  void VisitElaboratedType(const ElaboratedType *ET);
#endif
  void VisitMacroQualifiedType(const MacroQualifiedType *MQT);
  void VisitMemberPointerType(const MemberPointerType *MPT);

  void VisitNamedDecl(const NamedDecl *ND);
  void VisitTypedefDecl(const TypedefDecl *TD);
  void VisitTypeAliasDecl(const TypeAliasDecl *TAD);
  void VisitNamespaceDecl(const NamespaceDecl *ND);
  void VisitUsingDirectiveDecl(const UsingDirectiveDecl *UDD);
  void VisitNamespaceAliasDecl(const NamespaceAliasDecl *NAD);
  void VisitUsingDecl(const UsingDecl *UD);
  void VisitUsingShadowDecl(const UsingShadowDecl *USD);
  void VisitVarDecl(const VarDecl *VD);
  void VisitFieldDecl(const FieldDecl *FD);
  void VisitFunctionDecl(const FunctionDecl *FD);
  void VisitEnumDecl(const EnumDecl *ED);
  void VisitEnumConstantDecl(const EnumConstantDecl *ECD);
  void VisitRecordDecl(const RecordDecl *RD);
  void VisitCXXRecordDecl(const CXXRecordDecl *RD);
  void VisitClassTemplateSpecializationDecl(
      const ClassTemplateSpecializationDecl *SD);
  void VisitTemplateTypeParmDecl(const TemplateTypeParmDecl *D);
  void VisitNonTypeTemplateParmDecl(const NonTypeTemplateParmDecl *D);
  void VisitTemplateTemplateParmDecl(const TemplateTemplateParmDecl *D);
  void VisitLinkageSpecDecl(const LinkageSpecDecl *LSD);
  void VisitAccessSpecDecl(const AccessSpecDecl *ASD);
  void VisitFriendDecl(const FriendDecl *FD);

  void VisitObjCIvarDecl(const ObjCIvarDecl *D);
  void VisitObjCMethodDecl(const ObjCMethodDecl *D);
  void VisitObjCTypeParamDecl(const ObjCTypeParamDecl *D);
  void VisitObjCCategoryDecl(const ObjCCategoryDecl *D);
  void VisitObjCCategoryImplDecl(const ObjCCategoryImplDecl *D);
  void VisitObjCProtocolDecl(const ObjCProtocolDecl *D);
  void VisitObjCInterfaceDecl(const ObjCInterfaceDecl *D);
  void VisitObjCImplementationDecl(const ObjCImplementationDecl *D);
  void VisitObjCCompatibleAliasDecl(const ObjCCompatibleAliasDecl *D);
  void VisitObjCPropertyDecl(const ObjCPropertyDecl *D);
  void VisitObjCPropertyImplDecl(const ObjCPropertyImplDecl *D);
  void VisitBlockDecl(const BlockDecl *D);

  void VisitDeclRefExpr(const DeclRefExpr *DRE);
  void VisitPredefinedExpr(const PredefinedExpr *PE);
  void VisitUnaryOperator(const UnaryOperator *UO);
  void VisitBinaryOperator(const BinaryOperator *BO);
  void VisitCompoundAssignOperator(const CompoundAssignOperator *CAO);
  void VisitMemberExpr(const MemberExpr *ME);
  void VisitCXXNewExpr(const CXXNewExpr *NE);
  void VisitCXXDeleteExpr(const CXXDeleteExpr *DE);
  void VisitCXXThisExpr(const CXXThisExpr *TE);
  void VisitCastExpr(const CastExpr *CE);
  void VisitImplicitCastExpr(const ImplicitCastExpr *ICE);
  void VisitCallExpr(const CallExpr *CE);
  void VisitUnaryExprOrTypeTraitExpr(const UnaryExprOrTypeTraitExpr *TTE);
  void VisitSizeOfPackExpr(const SizeOfPackExpr *SOPE);
  void VisitUnresolvedLookupExpr(const UnresolvedLookupExpr *ULE);
  void VisitAddrLabelExpr(const AddrLabelExpr *ALE);
  void VisitCXXTypeidExpr(const CXXTypeidExpr *CTE);
  void VisitConstantExpr(const ConstantExpr *CE);
  void VisitInitListExpr(const InitListExpr *ILE);
  void VisitGenericSelectionExpr(const GenericSelectionExpr *GSE);
  void VisitCXXUnresolvedConstructExpr(const CXXUnresolvedConstructExpr *UCE);
  void VisitCXXConstructExpr(const CXXConstructExpr *CE);
  void VisitExprWithCleanups(const ExprWithCleanups *EWC);
  void VisitCXXBindTemporaryExpr(const CXXBindTemporaryExpr *BTE);
  void VisitMaterializeTemporaryExpr(const MaterializeTemporaryExpr *MTE);
  void VisitCXXDependentScopeMemberExpr(const CXXDependentScopeMemberExpr *ME);
  void VisitDependentScopeDeclRefExpr(const DependentScopeDeclRefExpr *DSDRE);

  void VisitObjCEncodeExpr(const ObjCEncodeExpr *OEE);
  void VisitObjCMessageExpr(const ObjCMessageExpr *OME);
  void VisitObjCBoxedExpr(const ObjCBoxedExpr *OBE);
  void VisitObjCSelectorExpr(const ObjCSelectorExpr *OSE);
  void VisitObjCProtocolExpr(const ObjCProtocolExpr *OPE);
  void VisitObjCPropertyRefExpr(const ObjCPropertyRefExpr *OPRE);
  void VisitObjCSubscriptRefExpr(const ObjCSubscriptRefExpr *OSRE);
  void VisitObjCIvarRefExpr(const ObjCIvarRefExpr *OIRE);
  void VisitObjCBoolLiteralExpr(const ObjCBoolLiteralExpr *OBLE);

  void VisitIntegerLiteral(const IntegerLiteral *IL);
  void VisitCharacterLiteral(const CharacterLiteral *CL);
  void VisitFixedPointLiteral(const FixedPointLiteral *FPL);
  void VisitFloatingLiteral(const FloatingLiteral *FL);
  void VisitStringLiteral(const StringLiteral *SL);
  void VisitCXXBoolLiteralExpr(const CXXBoolLiteralExpr *BLE);

  void VisitIfStmt(const IfStmt *IS);
  void VisitSwitchStmt(const SwitchStmt *SS);
  void VisitCaseStmt(const CaseStmt *CS);
  void VisitLabelStmt(const LabelStmt *LS);
  void VisitGotoStmt(const GotoStmt *GS);
  void VisitWhileStmt(const WhileStmt *WS);
  void VisitGCCAsmStmt(const GCCAsmStmt *AS);
  void VisitObjCAtCatchStmt(const ObjCAtCatchStmt *OACS);

  void VisitNullTemplateArgument(const TemplateArgument &TA);
  void VisitTypeTemplateArgument(const TemplateArgument &TA);
  void VisitDeclarationTemplateArgument(const TemplateArgument &TA);
  void VisitNullPtrTemplateArgument(const TemplateArgument &TA);
  void VisitIntegralTemplateArgument(const TemplateArgument &TA);
  void VisitTemplateTemplateArgument(const TemplateArgument &TA);
  void VisitTemplateExpansionTemplateArgument(const TemplateArgument &TA);
  void VisitExpressionTemplateArgument(const TemplateArgument &TA);
  void VisitPackTemplateArgument(const TemplateArgument &TA);

  void visitTextComment(const comments::TextComment *C,
                        const comments::FullComment *);
  void visitInlineCommandComment(const comments::InlineCommandComment *C,
                                 const comments::FullComment *);
  void visitHTMLStartTagComment(const comments::HTMLStartTagComment *C,
                                const comments::FullComment *);
  void visitHTMLEndTagComment(const comments::HTMLEndTagComment *C,
                              const comments::FullComment *);
  void visitBlockCommandComment(const comments::BlockCommandComment *C,
                                const comments::FullComment *);
  void visitParamCommandComment(const comments::ParamCommandComment *C,
                                const comments::FullComment *FC);
  void visitTParamCommandComment(const comments::TParamCommandComment *C,
                                 const comments::FullComment *FC);
  void visitVerbatimBlockComment(const comments::VerbatimBlockComment *C,
                                 const comments::FullComment *);
  void
  visitVerbatimBlockLineComment(const comments::VerbatimBlockLineComment *C,
                                const comments::FullComment *);
  void visitVerbatimLineComment(const comments::VerbatimLineComment *C,
                                const comments::FullComment *);
};

class JSONDumper : public ASTNodeTraverser<JSONDumper, JSONNodeDumper> {
  JSONNodeDumper NodeDumper;
  // The translation unit this dumper is bound to, when it was built from an
  // ASTContext. Null for the lower-level constructor, which is handed the
  // SourceManager and friends directly.
  ASTContext *TUContext = nullptr;

  template <typename SpecializationDecl>
  void writeTemplateDeclSpecialization(const SpecializationDecl *SD,
                                       bool DumpExplicitInst,
                                       bool DumpRefOnly) {
    bool DumpedAny = false;
    for (const auto *RedeclWithBadType : SD->redecls()) {
      // FIXME: The redecls() range sometimes has elements of a less-specific
      // type. (In particular, ClassTemplateSpecializationDecl::redecls() gives
      // us TagDecls, and should give CXXRecordDecls).
      const auto *Redecl = dyn_cast<SpecializationDecl>(RedeclWithBadType);
      if (!Redecl) {
        // Found the injected-class-name for a class template. This will be
        // dumped as part of its surrounding class so we don't need to dump it
        // here.
        assert(isa<CXXRecordDecl>(RedeclWithBadType) &&
               "expected an injected-class-name");
        continue;
      }

      switch (Redecl->getTemplateSpecializationKind()) {
      case TSK_ExplicitInstantiationDeclaration:
      case TSK_ExplicitInstantiationDefinition:
        if (!DumpExplicitInst)
          break;
        LLVM_FALLTHROUGH;
      case TSK_Undeclared:
      case TSK_ImplicitInstantiation:
        if (DumpRefOnly)
          NodeDumper.AddChild([=] { NodeDumper.writeBareDeclRef(Redecl); });
        else
          Visit(Redecl);
        DumpedAny = true;
        break;
      case TSK_ExplicitSpecialization:
        break;
      }
    }

    // Ensure we dump at least one decl for each specialization.
    if (!DumpedAny)
      NodeDumper.AddChild([=] { NodeDumper.writeBareDeclRef(SD); });
  }

  template <typename TemplateDecl>
  void writeTemplateDecl(const TemplateDecl *TD, bool DumpExplicitInst) {
    // FIXME: it would be nice to dump template parameters and specializations
    // to their own named arrays rather than shoving them into the "inner"
    // array. However, template declarations are currently being handled at the
    // wrong "level" of the traversal hierarchy and so it is difficult to
    // achieve without losing information elsewhere.

    dumpTemplateParameters(TD->getTemplateParameters());

    Visit(TD->getTemplatedDecl());

    for (const auto *Child : TD->specializations())
      writeTemplateDeclSpecialization(Child, DumpExplicitInst,
                                      !TD->isCanonicalDecl());
  }

public:
  // ShareStreamWith, when non-null, makes this dumper append to the node tree
  // that dumper is writing instead of starting one of its own. dumpProgram
  // uses it to put several translation units into a single program.
  JSONDumper(OutputBackend &OB, ASTContext &Ctx,
             const SerializationOptions &Opts,
             JSONDumper *ShareStreamWith = nullptr)
      : JSONDumper(OB, &Ctx.getCommentCommandTraits(),
                   &Ctx.getSourceManager(), Ctx.getPrintingPolicy(), Opts,
                   ShareStreamWith ? &ShareStreamWith->NodeDumper : nullptr) {
    TUContext = &Ctx;
  }
  JSONDumper(OutputBackend &OB, const comments::CommandTraits *Traits,
             const SourceManager *SM, const PrintingPolicy &PrintPolicy,
             const SerializationOptions &Opts,
             OutputStreamer *ShareStreamWith = nullptr)
      : NodeDumper(OB, SM, PrintPolicy, Traits, Opts, ShareStreamWith) {}

  // Write one program to OB: a single TranslationUnitDecl node whose inner[]
  // is the concatenation of the top-level declarations of every unit in
  // Units, in that order. Nothing is merged -- a declaration appearing in two
  // units (from a shared header, say) appears twice.
  //
  // Every unit must still be alive, and must have been parsed by this
  // process, for the ids emitted under PrintId to mean anything: they are
  // node addresses, so they are only unique while the contexts they were
  // allocated from are all live.
  static void dumpProgram(OutputBackend &OB,
                          llvm::ArrayRef<ASTContext *> Units,
                          const SerializationOptions &Opts);

  JSONNodeDumper &doGetNodeDelegate() { return NodeDumper; }

  void VisitFunctionTemplateDecl(const FunctionTemplateDecl *FTD) {
    writeTemplateDecl(FTD, true);
  }
  void VisitClassTemplateDecl(const ClassTemplateDecl *CTD) {
    writeTemplateDecl(CTD, false);
  }
  void VisitVarTemplateDecl(const VarTemplateDecl *VTD) {
    writeTemplateDecl(VTD, false);
  }

#if LLVM_VERSION_MAJOR < 19
  // clang's traverser grew this arm in 19; before that a CXXDefaultArgExpr is
  // a leaf. The argument a call actually passes then never reaches the dump --
  // `dim3 block(n)` leaves y and z with nothing under them -- and a consumer
  // reading the call reads an expression it cannot evaluate. Upstream's body,
  // so 19 and later stay on clang's own.
  void VisitCXXDefaultArgExpr(const CXXDefaultArgExpr *Node) {
    Visit(Node->getExpr());
  }
#endif

private:
  using BaseTraverser = ASTNodeTraverser<JSONDumper, JSONNodeDumper>;

  // Body of dumpProgram. Called on the dumper for the first unit -- that unit
  // supplies the TranslationUnitDecl node itself -- with the per-unit dumpers
  // in input order, all sharing this one's stream.
  void writeProgram(llvm::ArrayRef<std::unique_ptr<JSONDumper>> Units);

  void emitLaunchParams(ASTContext &Ctx);
  void emitLaunchParam(const cuda_launch::LaunchRecord &R, ASTContext &Ctx);
  void emitLaunchWarning(const cuda_launch::LaunchWarning &W);

  // Slot helpers — emit `"<Label>": <expr-shape>` inline as a single named
  // attribute on the current parent.
  void emitDim3Slot(StringRef Label, const cuda_launch::Dim3Axes &A,
                    ASTContext &Ctx);
  void emitExprSlot(StringRef Label, const Expr *E, ASTContext &Ctx,
                    int64_t DefaultValue);

  // Body emitters — invoked from within an AddChild / AddSingleChild lambda.
  // They write the body of one Expr-shaped object directly via JOS, applying
  // the resolution policy (const-fold > local-init > as-is).
  void emitResolvedExprBody(const Expr *E, ASTContext &Ctx);
  void emitAxisChild(const Expr *AxE, const cuda_launch::Dim3Axes &A,
                     StringRef AxisName, ASTContext &Ctx);

  // Synthesis helpers — write fabricated Expr-shaped bodies that don't
  // correspond to any real AST node.
  void emitSyntheticIntegerLiteralBody(int64_t V, StringRef TypeName = "int");
  void emitSyntheticDim3CtorBody(const cuda_launch::Dim3Axes &A,
                                 ASTContext &Ctx);
  void emitSyntheticMemberAxisBody(StringRef VarName, StringRef AxisName);

  // Const-binding emission. One labeled-array slot "const_bindings" with
  // an entry per ConstBinding; each entry carries the binding's name and
  // its initialiser expression, the latter routed through
  // emitResolvedExprBody so const-fold and pure-helper inlining apply
  // *to the init* (use sites elsewhere in the launch are unchanged).
  void emitConstBindings(
      llvm::ArrayRef<cuda_launch::LaunchRecord::ConstBinding> Bindings,
      ASTContext &Ctx);

  // Path-condition emission. Synthesizes a chain of && over the
  // surviving conjuncts (with each Negated entry wrapped in a
  // synthetic !), and emits as a single named slot named "path_condition".
  void emitPathCondition(
      llvm::ArrayRef<cuda_launch::LaunchRecord::PathConjunct> Conjuncts);
  // Body emitters for the synthetic && / ! wrappers.
  void emitSyntheticAndChainBody(
      llvm::ArrayRef<cuda_launch::LaunchRecord::PathConjunct> Conjuncts);
  void emitSyntheticUnaryNotBody(const Expr *Sub);
  // Body emitter for a synthetic compare: writes a BinaryOperator
  // (opcode ">=" or "<=") with a synthetic DeclRefExpr to Var on the
  // LHS and the original Bound Expr on the RHS. Used for the init-bound
  // conjunct derived from a monotone for-loop.
  void emitSyntheticCompareBody(const clang::VarDecl *Var,
                                const clang::Expr *Bound, bool IsGe);
  // Emit one PathConjunct as an AddChild — the conjunct's body is the
  // raw cond AST (or a synthetic ! around it when Negated).
  void emitConjunctChild(const cuda_launch::LaunchRecord::PathConjunct &PC);
  // A switch conjunct, as source a consumer already reads: `Cond == v` for a
  // single value, else an `||` chain of them (or `Cond != v` joined by `&&`
  // under Exclude), left-associative like the && chain above.
  void emitSwitchConjunctBody(const clang::Expr *Cond,
                              llvm::ArrayRef<int64_t> Values, bool Exclude);

  // Pure-helper inlining at launch slots. If a CallExpr at a slot
  // resolves to a single-return helper whose body is a pure expression
  // over the helper's parameters, emit the body inline with each
  // parameter DeclRefExpr substituted by the corresponding call-site
  // argument (each arg recursively going through emitResolvedExprBody).
  // Returns the helper's return-expression Expr if eligible, nullptr
  // otherwise. Cycle-guarded via InliningStack.
  const Expr *tryInlinePureCall(const clang::CallExpr *CE);

  // For `ME = obj.field`: if `obj` is a DeclRefExpr to a VarDecl whose
  // initialiser (peeled of paren/cast/EWC/MTE wrappers) is a
  // CXXConstructExpr, and that constructor has a CXXCtorInitializer for
  // `field` (a member-init-list entry), populate OutCtor / OutCCE /
  // OutFieldInit and return true. The caller emits OutFieldInit through
  // emitSubstitutedExprBody with a Subst built from OutCtor's params and
  // OutCCE's args. Returns false otherwise — fields initialised in the
  // constructor body (not the init-list), inherited / base inits, and
  // non-DeclRefExpr bases all bail out conservatively.
  bool tryResolveMemberAccessTargets(
      const clang::MemberExpr *ME,
      const clang::CXXConstructorDecl *&OutCtor,
      const clang::CXXConstructExpr *&OutCCE,
      const clang::Expr *&OutFieldInit) const;
  // Walk Body and emit it inline; DeclRefExpr to any param in Subst is
  // replaced by the substituted Expr (resolved via emitResolvedExprBody).
  // Subst is taken by value: AddChild captures defer past this function's
  // frame, so the lambdas need their own copy of the map.
  void emitSubstitutedExprBody(
      const clang::Expr *Body,
      llvm::DenseMap<const clang::VarDecl *, const clang::Expr *> Subst,
      clang::ASTContext &Ctx);

  // Stack of helpers currently being inlined; used to short-circuit
  // recursion / cycles.
  llvm::SmallVector<const clang::FunctionDecl *, 8> InliningStack;

  // Replicates the body of ASTNodeTraverser::Visit(Stmt*)'s lambda but
  // writes it inline into the current parent (no surrounding AddChild).
  // Used to splice an AST subtree into a single named slot.
  void emitStmtAsIsInline(const Stmt *S);
};

} // inline namespace c2j_dumper
} // namespace clang

#endif // LLVM_CLANG_AST_JSONNODEDUMPER_H
