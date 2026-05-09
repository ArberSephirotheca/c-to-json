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

#include "clang/Basic/SourceManager.h"
#include "JSONNodeDumper.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Lex/Lexer.h"
#include "llvm/ADT/StringSwitch.h"
#if LLVM_VERSION_MAJOR >= 17
#include "llvm/ADT/Twine.h"
#endif
using namespace clang;

void JSONNodeDumper::addPreviousDeclaration(const Decl *D) {
  switch (D->getKind()) {
#define DECL(DERIVED, BASE)                                                    \
  case Decl::DERIVED:                                                          \
    return writePreviousDeclImpl(cast<DERIVED##Decl>(D));
#define ABSTRACT_DECL(DECL)
#include "clang/AST/DeclNodes.inc"
#undef ABSTRACT_DECL
#undef DECL
  }
  llvm_unreachable("Decl that isn't part of DeclNodes.inc!");
}

void JSONNodeDumper::Visit(const concepts::Requirement *R) {
   if (!R)
     return;
  
   switch (R->getKind()) {
   case concepts::Requirement::RK_Type:
     JOS.attribute("kind", "TypeRequirement");
     break;
   case concepts::Requirement::RK_Simple:
     JOS.attribute("kind", "SimpleRequirement");
     break;
   case concepts::Requirement::RK_Compound:
     JOS.attribute("kind", "CompoundRequirement");
     break;
   case concepts::Requirement::RK_Nested:
     JOS.attribute("kind", "NestedRequirement");
     break;
   }
  
   if (auto *ER = dyn_cast<concepts::ExprRequirement>(R))
     attributeOnlyIfTrue("noexcept", ER->hasNoexceptRequirement());
  
   attributeOnlyIfTrue("isDependent", R->isDependent());
   if (!R->isDependent())
     JOS.attribute("satisfied", R->isSatisfied());
   attributeOnlyIfTrue("containsUnexpandedPack",
                       R->containsUnexpandedParameterPack());
 }
 
void JSONNodeDumper::Visit(const Attr *A) {
  const char *AttrName = nullptr;
  switch (A->getKind()) {
#define ATTR(X)                                                                \
  case attr::X:                                                                \
    AttrName = #X"Attr";                                                       \
    break;
#include "clang/Basic/AttrList.inc"
#undef ATTR
  }
  dumpId(A);
  JOS.attribute("kind", AttrName);
  JOS.attributeObject("range", [A, this] { writeSourceRange(A->getRange()); });
  attributeOnlyIfTrue("inherited", A->isInherited());
  attributeOnlyIfTrue("implicit", A->isImplicit());

  std::string buffer;
  llvm::raw_string_ostream tmp(buffer);
  A->printPretty(tmp, PrintPolicy);
  tmp.flush(); // Ensure buffer gets the contents of the stream
  JOS.attribute("value", buffer);

  // FIXME: it would be useful for us to output the spelling kind as well as
  // the actual spelling. This would allow us to distinguish between the
  // various attribute syntaxes, but we don't currently track that information
  // within the AST.
  JOS.attribute("spelling", A->getSpelling());

  InnerAttrVisitor::Visit(A);
}

void JSONNodeDumper::Visit(const Stmt *S) {
  if (!S)
    return;

  dumpId(S);
  JOS.attribute("kind", S->getStmtClassName());
  JOS.attributeObject("range",
                      [S, this] { writeSourceRange(S->getSourceRange()); });

  if (const auto *E = dyn_cast<Expr>(S)) {
    JOS.attribute("type", createQualType(E->getType()));
    const char *Category = nullptr;
    switch (E->getValueKind()) {
    case VK_LValue: Category = "lvalue"; break;
    case VK_XValue: Category = "xvalue"; break;
    case VK_PRValue: Category = "rvalue"; break;
    }
    JOS.attribute("valueCategory", Category);
  }
  InnerStmtVisitor::Visit(S);
}

void JSONNodeDumper::Visit(const Type *T) {
  dumpId(T);
  JOS.attribute("kind", (llvm::Twine(T->getTypeClassName()) + "Type").str());
  JOS.attribute("type", createQualType(QualType(T, 0), /*Desugar*/ false));
  attributeOnlyIfTrue("isDependent", T->isDependentType());
  attributeOnlyIfTrue("isInstantiationDependent",
                      T->isInstantiationDependentType());
  attributeOnlyIfTrue("isVariablyModified", T->isVariablyModifiedType());
  attributeOnlyIfTrue("containsUnexpandedPack",
                      T->containsUnexpandedParameterPack());
  attributeOnlyIfTrue("isImported", T->isFromAST());
  InnerTypeVisitor::Visit(T);
}

void JSONNodeDumper::Visit(QualType T) {
  dumpId(T.getAsOpaquePtr());
  JOS.attribute("kind", "QualType");
  JOS.attribute("type", createQualType(T));
  JOS.attribute("qualifiers", T.split().Quals.getAsString());
}

#if LLVM_VERSION_MAJOR >= 19
void JSONNodeDumper::Visit(TypeLoc TL) {
  if (TL.isNull())
    return;
  JOS.attribute("kind",
                (llvm::Twine(TL.getTypeLocClass() == TypeLoc::Qualified
                                 ? "Qualified"
                                 : TL.getTypePtr()->getTypeClassName()) +
                 "TypeLoc")
                    .str());
  JOS.attribute("type",
                createQualType(QualType(TL.getType()), /*Desugar=*/false));
  JOS.attributeObject("range",
                      [TL, this] { writeSourceRange(TL.getSourceRange()); });
}
#endif

void JSONNodeDumper::Visit(const Decl *D) {
  dumpId(D);

  if (!D)
    return;
  Context = &D->getASTContext();

  JOS.attribute("kind", (llvm::Twine(D->getDeclKindName()) + "Decl").str());
  JOS.attributeObject("loc",
                      [D, this] { writeSourceLocation(D->getLocation()); });
  JOS.attributeObject("range",
                      [D, this] { writeSourceRange(D->getSourceRange()); });
  attributeOnlyIfTrue("isImplicit", D->isImplicit());
  attributeOnlyIfTrue("isInvalid", D->isInvalidDecl());

  if (D->isUsed())
    JOS.attribute("isUsed", true);
  else if (D->isThisDeclarationReferenced())
    JOS.attribute("isReferenced", true);

  if (D->getLexicalDeclContext() != D->getDeclContext())
    JOS.attribute("parentDeclContext",
                  createPointerRepresentation(D->getDeclContext()));

  addPreviousDeclaration(D);
  InnerDeclVisitor::Visit(D);
}

void JSONNodeDumper::Visit(const comments::Comment *C,
                           const comments::FullComment *FC) {
  if (!C)
    return;

  dumpId(C);
  JOS.attribute("kind", C->getCommentKindName());
  JOS.attributeObject("loc",
                      [C, this] { writeSourceLocation(C->getLocation()); });
  JOS.attributeObject("range",
                      [C, this] { writeSourceRange(C->getSourceRange()); });

  InnerCommentVisitor::visit(C, FC);
}

void JSONNodeDumper::Visit(const TemplateArgument &TA, SourceRange R,
                           const Decl *From, StringRef Label) {
  JOS.attribute("kind", "TemplateArgument");
  if (R.isValid())
    JOS.attributeObject("range", [R, this] { writeSourceRange(R); });

  if (From)
    JOS.attribute(Label.empty() ? "fromDecl" : Label, createBareDeclRef(From));

  InnerTemplateArgVisitor::Visit(TA);
}

void JSONNodeDumper::Visit(const CXXCtorInitializer *Init) {
  JOS.attribute("kind", "CXXCtorInitializer");
  if (Init->isAnyMemberInitializer())
    JOS.attribute("anyInit", createBareDeclRef(Init->getAnyMember()));
  else if (Init->isBaseInitializer())
    JOS.attribute("baseInit",
                  createQualType(QualType(Init->getBaseClass(), 0)));
  else if (Init->isDelegatingInitializer())
    JOS.attribute("delegatingInit",
                  createQualType(Init->getTypeSourceInfo()->getType()));
  else
    llvm_unreachable("Unknown initializer type");
}

void JSONNodeDumper::Visit(const OMPClause *C) {}

#if LLVM_VERSION_MAJOR >= 19
void JSONNodeDumper::Visit(const OpenACCClause *C) {}
#endif

void JSONNodeDumper::Visit(const BlockDecl::Capture &C) {
  JOS.attribute("kind", "Capture");
  attributeOnlyIfTrue("byref", C.isByRef());
  attributeOnlyIfTrue("nested", C.isNested());
  if (C.getVariable())
    JOS.attribute("var", createBareDeclRef(C.getVariable()));
}

void JSONNodeDumper::Visit(const GenericSelectionExpr::ConstAssociation &A) {
  JOS.attribute("associationKind", A.getTypeSourceInfo() ? "case" : "default");
  attributeOnlyIfTrue("selected", A.isSelected());
}

void JSONNodeDumper::writeBareSourceLocation(SourceLocation Loc) {
  if (!SM)
    return;
  PresumedLoc Presumed = SM->getPresumedLoc(Loc);

  if (Presumed.isValid()) {
    JOS.attribute("file", Presumed.getFilename());
    JOS.attribute("line", Presumed.getLine());
    JOS.attribute("col", Presumed.getColumn());
    LastLocFilename = Presumed.getFilename();
    LastLocLine = Presumed.getLine();
  } else {
    // Implicit decls (e.g. std::align_val_t) have no source location, so
    // PresumedLoc is invalid and clang's stock dumper emits an empty {}.
    // Emit a synthetic position so downstream consumers that index by
    // location don't trip on the empty object.
    JOS.attribute("file", "<invalid>");
    JOS.attribute("line", 0);
    JOS.attribute("col", 0);
  }
}

void JSONNodeDumper::writeSourceLocation(SourceLocation Loc) {
  if (!SM)
    return;

  SourceLocation Spelling = SM->getSpellingLoc(Loc);
  SourceLocation Expansion = SM->getExpansionLoc(Loc);

  if (Expansion != Spelling) {
    // If the expansion and the spelling are different, output subobjects
    // describing both locations.
    JOS.attributeObject(
        "spellingLoc", [Spelling, this] { writeBareSourceLocation(Spelling); });
    JOS.attributeObject("expansionLoc", [Expansion, Loc, this] {
      writeBareSourceLocation(Expansion);
      // If there is a macro expansion, add extra information if the interesting
      // bit is the macro arg expansion.
      if (SM->isMacroArgExpansion(Loc))
        JOS.attribute("isMacroArgExpansion", true);
    });
  } else
    writeBareSourceLocation(Spelling);
}

void JSONNodeDumper::writeSourceRange(SourceRange R) {
  JOS.attributeObject("begin",
                      [R, this] { writeSourceLocation(R.getBegin()); });
  JOS.attributeObject("end", [R, this] { writeSourceLocation(R.getEnd()); });
}

void JSONNodeDumper::dumpId(const void *Ptr) {
  if (Opts.PrintId) {
    JOS.attribute("id", createPointerRepresentation(Ptr));
  }
}

std::string JSONNodeDumper::createPointerRepresentation(const void *Ptr) {
  // Because JSON stores integer values as signed 64-bit integers, trying to
  // represent them as such makes for very ugly pointer values in the resulting
  // output. Instead, we convert the value to hex and treat it as a string.
#if LLVM_VERSION_MAJOR >= 17
  return "0x" + llvm::Twine::utohexstr(reinterpret_cast<uint64_t>(Ptr)).str();
#else
  return "0x" + llvm::utohexstr(reinterpret_cast<uint64_t>(Ptr), true);
#endif
}

llvm::json::Object JSONNodeDumper::createQualType(QualType QT, bool Desugar) {
  SplitQualType SQT = QT.split();
  llvm::json::Object Ret{{"qualType", QualType::getAsString(SQT, PrintPolicy)}};

  if (Desugar && !QT.isNull()) {
    SplitQualType DSQT = QT.getSplitDesugaredType();
    if (DSQT != SQT)
      Ret["desugaredQualType"] = QualType::getAsString(DSQT, PrintPolicy);
  }
  return Ret;
}

void JSONNodeDumper::writeBareDeclRef(const Decl *D) {
  dumpId(D);
  if (!D)
    return;

  JOS.attribute("kind", (llvm::Twine(D->getDeclKindName()) + "Decl").str());
  if (const auto *ND = dyn_cast<NamedDecl>(D))
    JOS.attribute("name", ND->getDeclName().getAsString());
  if (const auto *VD = dyn_cast<ValueDecl>(D))
    JOS.attribute("type", createQualType(VD->getType()));
}

llvm::json::Object JSONNodeDumper::createBareDeclRef(const Decl *D) {
  llvm::json::Object Ret{};
  if (Opts.PrintId) {
    Ret["id"] = createPointerRepresentation(D);
  }
  if (!D)
    return Ret;

  Ret["kind"] = (llvm::Twine(D->getDeclKindName()) + "Decl").str();
  if (const auto *ND = dyn_cast<NamedDecl>(D))
    Ret["name"] = ND->getDeclName().getAsString();
  if (const auto *VD = dyn_cast<ValueDecl>(D))
    Ret["type"] = createQualType(VD->getType());
  return Ret;
}

llvm::json::Array JSONNodeDumper::createCastPath(const CastExpr *C) {
  llvm::json::Array Ret;
  if (C->path_empty())
    return Ret;

  for (auto I = C->path_begin(), E = C->path_end(); I != E; ++I) {
    const CXXBaseSpecifier *Base = *I;
    const auto *RD =
        cast<CXXRecordDecl>(Base->getType()->getAs<RecordType>()->getDecl());

    llvm::json::Object Val{{"name", RD->getName()}};
    if (Base->isVirtual())
      Val["isVirtual"] = true;
    Ret.push_back(std::move(Val));
  }
  return Ret;
}

#define FIELD2(Name, Flag)  if (RD->Flag()) Ret[Name] = true
#define FIELD1(Flag)        FIELD2(#Flag, Flag)

static llvm::json::Object
createDefaultConstructorDefinitionData(const CXXRecordDecl *RD) {
  llvm::json::Object Ret;

  FIELD2("exists", hasDefaultConstructor);
  FIELD2("trivial", hasTrivialDefaultConstructor);
  FIELD2("nonTrivial", hasNonTrivialDefaultConstructor);
  FIELD2("userProvided", hasUserProvidedDefaultConstructor);
  FIELD2("isConstexpr", hasConstexprDefaultConstructor);
  FIELD2("needsImplicit", needsImplicitDefaultConstructor);
  FIELD2("defaultedIsConstexpr", defaultedDefaultConstructorIsConstexpr);

  return Ret;
}

static llvm::json::Object
createCopyConstructorDefinitionData(const CXXRecordDecl *RD) {
  llvm::json::Object Ret;

  FIELD2("simple", hasSimpleCopyConstructor);
  FIELD2("trivial", hasTrivialCopyConstructor);
  FIELD2("nonTrivial", hasNonTrivialCopyConstructor);
  FIELD2("userDeclared", hasUserDeclaredCopyConstructor);
  FIELD2("hasConstParam", hasCopyConstructorWithConstParam);
  FIELD2("implicitHasConstParam", implicitCopyConstructorHasConstParam);
  FIELD2("needsImplicit", needsImplicitCopyConstructor);
  FIELD2("needsOverloadResolution", needsOverloadResolutionForCopyConstructor);
  if (!RD->needsOverloadResolutionForCopyConstructor())
    FIELD2("defaultedIsDeleted", defaultedCopyConstructorIsDeleted);

  return Ret;
}

static llvm::json::Object
createMoveConstructorDefinitionData(const CXXRecordDecl *RD) {
  llvm::json::Object Ret;

  FIELD2("exists", hasMoveConstructor);
  FIELD2("simple", hasSimpleMoveConstructor);
  FIELD2("trivial", hasTrivialMoveConstructor);
  FIELD2("nonTrivial", hasNonTrivialMoveConstructor);
  FIELD2("userDeclared", hasUserDeclaredMoveConstructor);
  FIELD2("needsImplicit", needsImplicitMoveConstructor);
  FIELD2("needsOverloadResolution", needsOverloadResolutionForMoveConstructor);
  if (!RD->needsOverloadResolutionForMoveConstructor())
    FIELD2("defaultedIsDeleted", defaultedMoveConstructorIsDeleted);

  return Ret;
}

static llvm::json::Object
createCopyAssignmentDefinitionData(const CXXRecordDecl *RD) {
  llvm::json::Object Ret;

  FIELD2("trivial", hasTrivialCopyAssignment);
  FIELD2("nonTrivial", hasNonTrivialCopyAssignment);
  FIELD2("hasConstParam", hasCopyAssignmentWithConstParam);
  FIELD2("implicitHasConstParam", implicitCopyAssignmentHasConstParam);
  FIELD2("userDeclared", hasUserDeclaredCopyAssignment);
  FIELD2("needsImplicit", needsImplicitCopyAssignment);
  FIELD2("needsOverloadResolution", needsOverloadResolutionForCopyAssignment);

  return Ret;
}

static llvm::json::Object
createMoveAssignmentDefinitionData(const CXXRecordDecl *RD) {
  llvm::json::Object Ret;

  FIELD2("exists", hasMoveAssignment);
  FIELD2("simple", hasSimpleMoveAssignment);
  FIELD2("trivial", hasTrivialMoveAssignment);
  FIELD2("nonTrivial", hasNonTrivialMoveAssignment);
  FIELD2("userDeclared", hasUserDeclaredMoveAssignment);
  FIELD2("needsImplicit", needsImplicitMoveAssignment);
  FIELD2("needsOverloadResolution", needsOverloadResolutionForMoveAssignment);

  return Ret;
}

static llvm::json::Object
createDestructorDefinitionData(const CXXRecordDecl *RD) {
  llvm::json::Object Ret;

  FIELD2("simple", hasSimpleDestructor);
  FIELD2("irrelevant", hasIrrelevantDestructor);
  FIELD2("trivial", hasTrivialDestructor);
  FIELD2("nonTrivial", hasNonTrivialDestructor);
  FIELD2("userDeclared", hasUserDeclaredDestructor);
  FIELD2("needsImplicit", needsImplicitDestructor);
  FIELD2("needsOverloadResolution", needsOverloadResolutionForDestructor);
  if (!RD->needsOverloadResolutionForDestructor())
    FIELD2("defaultedIsDeleted", defaultedDestructorIsDeleted);

  return Ret;
}

llvm::json::Object
JSONNodeDumper::createCXXRecordDefinitionData(const CXXRecordDecl *RD) {
  llvm::json::Object Ret;

  // This data is common to all C++ classes.
  FIELD1(isGenericLambda);
  FIELD1(isLambda);
  FIELD1(isEmpty);
  FIELD1(isAggregate);
  FIELD1(isStandardLayout);
  FIELD1(isTriviallyCopyable);
  FIELD1(isPOD);
  FIELD1(isTrivial);
  FIELD1(isPolymorphic);
  FIELD1(isAbstract);
  FIELD1(isLiteral);
  FIELD1(canPassInRegisters);
  FIELD1(hasUserDeclaredConstructor);
  FIELD1(hasConstexprNonCopyMoveConstructor);
  FIELD1(hasMutableFields);
  FIELD1(hasVariantMembers);
  FIELD2("canConstDefaultInit", allowConstDefaultInit);

  Ret["defaultCtor"] = createDefaultConstructorDefinitionData(RD);
  Ret["copyCtor"] = createCopyConstructorDefinitionData(RD);
  Ret["moveCtor"] = createMoveConstructorDefinitionData(RD);
  Ret["copyAssign"] = createCopyAssignmentDefinitionData(RD);
  Ret["moveAssign"] = createMoveAssignmentDefinitionData(RD);
  Ret["dtor"] = createDestructorDefinitionData(RD);

  return Ret;
}

#undef FIELD1
#undef FIELD2

std::string JSONNodeDumper::createAccessSpecifier(AccessSpecifier AS) {
  switch (AS) {
  case AS_none: return "none";
  case AS_private: return "private";
  case AS_protected: return "protected";
  case AS_public: return "public";
  }
  llvm_unreachable("Unknown access specifier");
}

llvm::json::Object
JSONNodeDumper::createCXXBaseSpecifier(const CXXBaseSpecifier &BS) {
  llvm::json::Object Ret;

  Ret["type"] = createQualType(BS.getType());
  Ret["access"] = createAccessSpecifier(BS.getAccessSpecifier());
  Ret["writtenAccess"] =
      createAccessSpecifier(BS.getAccessSpecifierAsWritten());
  if (BS.isVirtual())
    Ret["isVirtual"] = true;
  if (BS.isPackExpansion())
    Ret["isPackExpansion"] = true;

  return Ret;
}

void JSONNodeDumper::VisitTypedefType(const TypedefType *TT) {
  JOS.attribute("decl", createBareDeclRef(TT->getDecl()));
}

void JSONNodeDumper::VisitFunctionType(const FunctionType *T) {
  FunctionType::ExtInfo E = T->getExtInfo();
  attributeOnlyIfTrue("noreturn", E.getNoReturn());
  attributeOnlyIfTrue("producesResult", E.getProducesResult());
  if (E.getHasRegParm())
    JOS.attribute("regParm", E.getRegParm());
  JOS.attribute("cc", FunctionType::getNameForCallConv(E.getCC()));
}

void JSONNodeDumper::VisitFunctionProtoType(const FunctionProtoType *T) {
  FunctionProtoType::ExtProtoInfo E = T->getExtProtoInfo();
  attributeOnlyIfTrue("trailingReturn", E.HasTrailingReturn);
  attributeOnlyIfTrue("const", T->isConst());
  attributeOnlyIfTrue("volatile", T->isVolatile());
  attributeOnlyIfTrue("restrict", T->isRestrict());
  attributeOnlyIfTrue("variadic", E.Variadic);
  switch (E.RefQualifier) {
  case RQ_LValue: JOS.attribute("refQualifier", "&"); break;
  case RQ_RValue: JOS.attribute("refQualifier", "&&"); break;
  case RQ_None: break;
  }
  switch (E.ExceptionSpec.Type) {
  case EST_DynamicNone:
  case EST_Dynamic: {
    JOS.attribute("exceptionSpec", "throw");
    llvm::json::Array Types;
    for (QualType QT : E.ExceptionSpec.Exceptions)
      Types.push_back(createQualType(QT));
    JOS.attribute("exceptionTypes", std::move(Types));
  } break;
  case EST_MSAny:
    JOS.attribute("exceptionSpec", "throw");
    JOS.attribute("throwsAny", true);
    break;
  case EST_BasicNoexcept:
    JOS.attribute("exceptionSpec", "noexcept");
    break;
  case EST_NoexceptTrue:
  case EST_NoexceptFalse:
    JOS.attribute("exceptionSpec", "noexcept");
    JOS.attribute("conditionEvaluatesTo",
                E.ExceptionSpec.Type == EST_NoexceptTrue);
    //JOS.attributeWithCall("exceptionSpecExpr",
    //                    [this, E]() { Visit(E.ExceptionSpec.NoexceptExpr); });
    break;
  case EST_NoThrow:
    JOS.attribute("exceptionSpec", "nothrow");
    break;
  // FIXME: I cannot find a way to trigger these cases while dumping the AST. I
  // suspect you can only run into them when executing an AST dump from within
  // the debugger, which is not a use case we worry about for the JSON dumping
  // feature.
  case EST_DependentNoexcept:
  case EST_Unevaluated:
  case EST_Uninstantiated:
  case EST_Unparsed:
  case EST_None: break;
  }
  VisitFunctionType(T);
}

void JSONNodeDumper::VisitRValueReferenceType(const ReferenceType *RT) {
  attributeOnlyIfTrue("spelledAsLValue", RT->isSpelledAsLValue());
}
#if LLVM_VERSION_MAJOR >= 18
#define ARRAY_SIZE_MODIFIER ArraySizeModifier
#else
#define ARRAY_SIZE_MODIFIER ArrayType
#endif

void JSONNodeDumper::VisitArrayType(const ArrayType *AT) {
  switch (AT->getSizeModifier()) {
  case ARRAY_SIZE_MODIFIER::Star:
    JOS.attribute("sizeModifier", "*");
    break;
  case ARRAY_SIZE_MODIFIER::Static:
    JOS.attribute("sizeModifier", "static");
    break;
  case ARRAY_SIZE_MODIFIER::Normal:
    break;
  }

  std::string Str = AT->getIndexTypeQualifiers().getAsString();
  if (!Str.empty())
    JOS.attribute("indexTypeQualifiers", Str);
}

void JSONNodeDumper::VisitConstantArrayType(const ConstantArrayType *CAT) {
  // FIXME: this should use ZExt instead of SExt, but JSON doesn't allow a
  // narrowing conversion to int64_t so it cannot be expressed.
  JOS.attribute("size", CAT->getSize().getSExtValue());
  VisitArrayType(CAT);
}

void JSONNodeDumper::VisitDependentSizedExtVectorType(
    const DependentSizedExtVectorType *VT) {
  JOS.attributeObject(
      "attrLoc", [VT, this] { writeSourceLocation(VT->getAttributeLoc()); });
}

#if LLVM_VERSION_MAJOR >= 18
#define VECTOR_KIND VectorKind
#else
#define VECTOR_KIND VectorType
#endif

void JSONNodeDumper::VisitVectorType(const VectorType *VT) {
  JOS.attribute("numElements", VT->getNumElements());
  switch (VT->getVectorKind()) {
#if LLVM_VERSION_MAJOR >= 18
  case VectorKind::Generic:
#else
  case VectorType::GenericVector:
#endif
    break;
  case VECTOR_KIND::AltiVecVector:
    JOS.attribute("vectorKind", "altivec");
    break;
  case VECTOR_KIND::AltiVecPixel:
    JOS.attribute("vectorKind", "altivec pixel");
    break;
  case VECTOR_KIND::AltiVecBool:
    JOS.attribute("vectorKind", "altivec bool");
    break;
#if LLVM_VERSION_MAJOR >= 18
  case VectorKind::Neon:
#else
  case VectorType::NeonVector:
#endif
    JOS.attribute("vectorKind", "neon");
    break;
#if LLVM_VERSION_MAJOR >= 18
  case VectorKind::NeonPoly:
#else
  case VectorType::NeonPolyVector:
#endif
    JOS.attribute("vectorKind", "neon poly");
    break;
#if LLVM_VERSION_MAJOR >= 18
  case VectorKind::SveFixedLengthData:
#else
  case VectorType::SveFixedLengthDataVector:
#endif
    JOS.attribute("vectorKind", "fixed-length sve data vector");
    break;
#if LLVM_VERSION_MAJOR >= 18
  case VectorKind::SveFixedLengthPredicate:
#else
  case VectorType::SveFixedLengthPredicateVector:
#endif
    JOS.attribute("vectorKind", "fixed-length sve predicate vector");
    break;
#if LLVM_VERSION_MAJOR == 17
  case VectorType::RVVFixedLengthDataVector:
    JOS.attribute("vectorKind", "fixed-length data vector");
    break;
#endif
#if LLVM_VERSION_MAJOR >= 18
  case VectorKind::RVVFixedLengthData:
    JOS.attribute("vectorKind", "fixed-length data vector");
    break;
  case VectorKind::RVVFixedLengthMask:
    JOS.attribute("vectorKind", "fixed-length mask vector");
    break;
#if LLVM_VERSION_MAJOR >= 20
  case VectorKind::RVVFixedLengthMask_1:
    JOS.attribute("vectorKind", "fixed-length mask 1");
    break;
  case VectorKind::RVVFixedLengthMask_2:
    JOS.attribute("vectorKind", "fixed-length mask 2");
    break;
  case VectorKind::RVVFixedLengthMask_4:
    JOS.attribute("vectorKind", "fixed-length mask 4");
    break;
#endif
#endif
  }
}

void JSONNodeDumper::VisitUnresolvedUsingType(const UnresolvedUsingType *UUT) {
  JOS.attribute("decl", createBareDeclRef(UUT->getDecl()));
}

void JSONNodeDumper::VisitUnaryTransformType(const UnaryTransformType *UTT) {
  switch (UTT->getUTTKind()) {
#if LLVM_VERSION_MAJOR >= 16
  case UnaryTransformType::RemoveVolatile:
    JOS.attribute("transformKind", "remove_volatile");
    break;
  case UnaryTransformType::RemoveRestrict:
    JOS.attribute("transformKind", "remove_restrict");
    break;
  case UnaryTransformType::RemoveReference:
    JOS.attribute("transformKind", "remove_reference");
    break;
  case UnaryTransformType::RemovePointer:
    JOS.attribute("transformKind", "remove_pointer");
    break;
  case UnaryTransformType::RemoveExtent:
    JOS.attribute("transformKind", "remove_extent");
    break;
  case UnaryTransformType::RemoveCVRef:
    JOS.attribute("transformKind", "remove_cv_ref");
    break;
  case UnaryTransformType::RemoveCV:
    JOS.attribute("transformKind", "remove_cv");
    break;
  case UnaryTransformType::RemoveConst:
    JOS.attribute("transformKind", "remove_const");
    break;
  case UnaryTransformType::RemoveAllExtents:
    JOS.attribute("transformKind", "remove_all_extents");
    break;
  case UnaryTransformType::MakeUnsigned:
    JOS.attribute("transformKind", "make_unsigned");
    break;
  case UnaryTransformType::MakeSigned:
    JOS.attribute("transformKind", "make_signed");
    break;
  case UnaryTransformType::Decay:
    JOS.attribute("transformKind", "decay");
    break;
  case UnaryTransformType::AddRvalueReference:
    JOS.attribute("transformKind", "add_rvalue_reference");
    break;
  case UnaryTransformType::AddPointer:
    JOS.attribute("transformKind", "add_pointer");
    break;
  case UnaryTransformType::AddLvalueReference:
    JOS.attribute("transformKind", "add_lvalue_reference");
    break;
#endif
  case UnaryTransformType::EnumUnderlyingType:
    JOS.attribute("transformKind", "underlying_type");
    break;
  }
}

void JSONNodeDumper::VisitTagType(const TagType *TT) {
  JOS.attribute("decl", createBareDeclRef(TT->getDecl()));
}

void JSONNodeDumper::VisitTemplateTypeParmType(
    const TemplateTypeParmType *TTPT) {
  JOS.attribute("depth", TTPT->getDepth());
  JOS.attribute("index", TTPT->getIndex());
  attributeOnlyIfTrue("isPack", TTPT->isParameterPack());
  JOS.attribute("decl", createBareDeclRef(TTPT->getDecl()));
}

void JSONNodeDumper::VisitAutoType(const AutoType *AT) {
  JOS.attribute("undeduced", !AT->isDeduced());
  switch (AT->getKeyword()) {
  case AutoTypeKeyword::Auto:
    JOS.attribute("typeKeyword", "auto");
    break;
  case AutoTypeKeyword::DecltypeAuto:
    JOS.attribute("typeKeyword", "decltype(auto)");
    break;
  case AutoTypeKeyword::GNUAutoType:
    JOS.attribute("typeKeyword", "__auto_type");
    break;
  }
}

void JSONNodeDumper::VisitTemplateSpecializationType(
    const TemplateSpecializationType *TST) {
  attributeOnlyIfTrue("isAlias", TST->isTypeAlias());

  std::string Str;
  llvm::raw_string_ostream OS(Str);
  TST->getTemplateName().print(OS, PrintPolicy);
  JOS.attribute("templateName", OS.str());
}

void JSONNodeDumper::VisitInjectedClassNameType(
    const InjectedClassNameType *ICNT) {
  JOS.attribute("decl", createBareDeclRef(ICNT->getDecl()));
}

void JSONNodeDumper::VisitObjCInterfaceType(const ObjCInterfaceType *OIT) {
  JOS.attribute("decl", createBareDeclRef(OIT->getDecl()));
}

void JSONNodeDumper::VisitPackExpansionType(const PackExpansionType *PET) {
#if LLVM_VERSION_MAJOR >= 21
  if (UnsignedOrNone N = PET->getNumExpansions())
#elif LLVM_VERSION_MAJOR >= 17
  if (std::optional<unsigned> N = PET->getNumExpansions())
#else
  if (llvm::Optional<unsigned> N = PET->getNumExpansions())
#endif
    JOS.attribute("numExpansions", *N);
}

#if LLVM_VERSION_MAJOR < 22
void JSONNodeDumper::VisitElaboratedType(const ElaboratedType *ET) {
  if (const NestedNameSpecifier *NNS = ET->getQualifier()) {
    std::string Str;
    llvm::raw_string_ostream OS(Str);
    NNS->print(OS, PrintPolicy, /*ResolveTemplateArgs*/ true);
    JOS.attribute("qualifier", OS.str());
  }
  if (const TagDecl *TD = ET->getOwnedTagDecl())
    JOS.attribute("ownedTagDecl", createBareDeclRef(TD));
}
#endif

void JSONNodeDumper::VisitMacroQualifiedType(const MacroQualifiedType *MQT) {
  JOS.attribute("macroName", MQT->getMacroIdentifier()->getName());
}

void JSONNodeDumper::VisitMemberPointerType(const MemberPointerType *MPT) {
  attributeOnlyIfTrue("isData", MPT->isMemberDataPointer());
  attributeOnlyIfTrue("isFunction", MPT->isMemberFunctionPointer());
}

void JSONNodeDumper::VisitNamedDecl(const NamedDecl *ND) {
  if (ND && ND->getDeclName())
    JOS.attribute("name", ND->getNameAsString());
}

void JSONNodeDumper::VisitTypedefDecl(const TypedefDecl *TD) {
  VisitNamedDecl(TD);
  JOS.attribute("type", createQualType(TD->getUnderlyingType()));
}

void JSONNodeDumper::VisitTypeAliasDecl(const TypeAliasDecl *TAD) {
  VisitNamedDecl(TAD);
  JOS.attribute("type", createQualType(TAD->getUnderlyingType()));
}

void JSONNodeDumper::VisitNamespaceDecl(const NamespaceDecl *ND) {
  VisitNamedDecl(ND);
  attributeOnlyIfTrue("isInline", ND->isInline());
#if LLVM_VERSION_MAJOR >= 19
  attributeOnlyIfTrue("isNested", ND->isNested());
  if (!ND->isFirstDecl())
    JOS.attribute("originalNamespace", createBareDeclRef(ND->getFirstDecl()));
#else
  if (!ND->isOriginalNamespace())
    JOS.attribute("originalNamespace",
                  createBareDeclRef(ND->getOriginalNamespace()));
#endif
}

void JSONNodeDumper::VisitUsingDirectiveDecl(const UsingDirectiveDecl *UDD) {
  JOS.attribute("nominatedNamespace",
                createBareDeclRef(UDD->getNominatedNamespace()));
}

void JSONNodeDumper::VisitNamespaceAliasDecl(const NamespaceAliasDecl *NAD) {
  VisitNamedDecl(NAD);
  JOS.attribute("aliasedNamespace",
                createBareDeclRef(NAD->getAliasedNamespace()));
}

void JSONNodeDumper::VisitUsingDecl(const UsingDecl *UD) {
  std::string Name;
#if LLVM_VERSION_MAJOR >= 22
  if (NestedNameSpecifier NNS = UD->getQualifier()) {
    llvm::raw_string_ostream SOS(Name);
    NNS.print(SOS, UD->getASTContext().getPrintingPolicy());
  }
#else
  if (const NestedNameSpecifier *NNS = UD->getQualifier()) {
    llvm::raw_string_ostream SOS(Name);
    NNS->print(SOS, UD->getASTContext().getPrintingPolicy());
  }
#endif
  Name += UD->getNameAsString();
  JOS.attribute("name", Name);
}

void JSONNodeDumper::VisitUsingShadowDecl(const UsingShadowDecl *USD) {
  JOS.attribute("target", createBareDeclRef(USD->getTargetDecl()));
}

void JSONNodeDumper::VisitVarDecl(const VarDecl *VD) {
  VisitNamedDecl(VD);
  JOS.attribute("type", createQualType(VD->getType()));

  StorageClass SC = VD->getStorageClass();
  if (SC != SC_None)
    JOS.attribute("storageClass", VarDecl::getStorageClassSpecifierString(SC));
  switch (VD->getTLSKind()) {
  case VarDecl::TLS_Dynamic: JOS.attribute("tls", "dynamic"); break;
  case VarDecl::TLS_Static: JOS.attribute("tls", "static"); break;
  case VarDecl::TLS_None: break;
  }
  attributeOnlyIfTrue("nrvo", VD->isNRVOVariable());
  attributeOnlyIfTrue("inline", VD->isInline());
  attributeOnlyIfTrue("constexpr", VD->isConstexpr());
  attributeOnlyIfTrue("modulePrivate", VD->isModulePrivate());
  if (VD->hasInit()) {
    switch (VD->getInitStyle()) {
    case VarDecl::CInit: JOS.attribute("init", "c");  break;
    case VarDecl::CallInit: JOS.attribute("init", "call"); break;
    case VarDecl::ListInit: JOS.attribute("init", "list"); break;
#if LLVM_VERSION_MAJOR >= 16
    case VarDecl::ParenListInit: JOS.attribute("init", "paren_list"); break;
#endif
    }
  }
  attributeOnlyIfTrue("isParameterPack", VD->isParameterPack());
}

void JSONNodeDumper::VisitFieldDecl(const FieldDecl *FD) {
  VisitNamedDecl(FD);
  JOS.attribute("type", createQualType(FD->getType()));
  attributeOnlyIfTrue("mutable", FD->isMutable());
  attributeOnlyIfTrue("modulePrivate", FD->isModulePrivate());
  attributeOnlyIfTrue("isBitfield", FD->isBitField());
  attributeOnlyIfTrue("hasInClassInitializer", FD->hasInClassInitializer());
}

void JSONNodeDumper::VisitFunctionDecl(const FunctionDecl *FD) {
  VisitNamedDecl(FD);
  JOS.attribute("type", createQualType(FD->getType()));
  StorageClass SC = FD->getStorageClass();
  if (SC != SC_None)
    JOS.attribute("storageClass", VarDecl::getStorageClassSpecifierString(SC));
  attributeOnlyIfTrue("inline", FD->isInlineSpecified());
  attributeOnlyIfTrue("virtual", FD->isVirtualAsWritten());
#if LLVM_VERSION_MAJOR >= 18
  attributeOnlyIfTrue("pure", FD->isPureVirtual());
#else
  attributeOnlyIfTrue("pure", FD->isPure());
#endif
  attributeOnlyIfTrue("explicitlyDeleted", FD->isDeletedAsWritten());
  attributeOnlyIfTrue("constexpr", FD->isConstexpr());
  attributeOnlyIfTrue("variadic", FD->isVariadic());

  if (FD->isDefaulted())
    JOS.attribute("explicitlyDefaulted",
                  FD->isDeleted() ? "deleted" : "default");

  // Template specialisation metadata. When this FunctionDecl is an
  // implicit/explicit instantiation of a function template, emit the
  // resolved template-argument list and the kind of specialisation, so
  // downstream consumers (faial) can link the concrete decl back to its
  // template and the argument values that produced it.
  if (const TemplateArgumentList *TAL =
          FD->getTemplateSpecializationArgs()) {
    JOS.attributeArray("templateArgs", [TAL, this] {
      for (const TemplateArgument &TA : TAL->asArray())
        JOS.object([&TA, this] { Visit(TA); });
    });
    const char *SK = nullptr;
    switch (FD->getTemplateSpecializationKind()) {
    case TSK_Undeclared: SK = "Undeclared"; break;
    case TSK_ImplicitInstantiation: SK = "ImplicitInstantiation"; break;
    case TSK_ExplicitSpecialization: SK = "ExplicitSpecialization"; break;
    case TSK_ExplicitInstantiationDeclaration:
      SK = "ExplicitInstantiationDeclaration"; break;
    case TSK_ExplicitInstantiationDefinition:
      SK = "ExplicitInstantiationDefinition"; break;
    }
    if (SK)
      JOS.attribute("specializationKind", SK);
    if (const FunctionTemplateDecl *PT = FD->getPrimaryTemplate())
      JOS.attribute("primaryTemplate", createBareDeclRef(PT));
  }
}

void JSONNodeDumper::VisitEnumDecl(const EnumDecl *ED) {
  VisitNamedDecl(ED);
  if (ED->isFixed())
    JOS.attribute("fixedUnderlyingType", createQualType(ED->getIntegerType()));
  if (ED->isScoped())
    JOS.attribute("scopedEnumTag",
                  ED->isScopedUsingClassTag() ? "class" : "struct");
}
void JSONNodeDumper::VisitEnumConstantDecl(const EnumConstantDecl *ECD) {
  VisitNamedDecl(ECD);
  JOS.attribute("type", createQualType(ECD->getType()));
}

void JSONNodeDumper::VisitRecordDecl(const RecordDecl *RD) {
  VisitNamedDecl(RD);
  JOS.attribute("tagUsed", RD->getKindName());
  attributeOnlyIfTrue("completeDefinition", RD->isCompleteDefinition());
}
void JSONNodeDumper::VisitCXXRecordDecl(const CXXRecordDecl *RD) {
  VisitRecordDecl(RD);

  // All other information requires a complete definition.
  if (!RD->isCompleteDefinition())
    return;

  JOS.attribute("definitionData", createCXXRecordDefinitionData(RD));
  if (RD->getNumBases()) {
    JOS.attributeArray("bases", [this, RD] {
      for (const auto &Spec : RD->bases())
        JOS.value(createCXXBaseSpecifier(Spec));
    });
  }
}

void JSONNodeDumper::VisitTemplateTypeParmDecl(const TemplateTypeParmDecl *D) {
  VisitNamedDecl(D);
  JOS.attribute("tagUsed", D->wasDeclaredWithTypename() ? "typename" : "class");
  JOS.attribute("depth", D->getDepth());
  JOS.attribute("index", D->getIndex());
  attributeOnlyIfTrue("isParameterPack", D->isParameterPack());

  if (D->hasDefaultArgument())
    JOS.attributeObject("defaultArg", [=] {
      Visit(
#if LLVM_VERSION_MAJOR >= 19
            D->getDefaultArgument().getArgument(), SourceRange(),
#else
            D->getDefaultArgument(), SourceRange(),
#endif
            D->getDefaultArgStorage().getInheritedFrom(),
            D->defaultArgumentWasInherited() ? "inherited from" : "previous");
    });
}

void JSONNodeDumper::VisitNonTypeTemplateParmDecl(
    const NonTypeTemplateParmDecl *D) {
  VisitNamedDecl(D);
  JOS.attribute("type", createQualType(D->getType()));
  JOS.attribute("depth", D->getDepth());
  JOS.attribute("index", D->getIndex());
  attributeOnlyIfTrue("isParameterPack", D->isParameterPack());

  if (D->hasDefaultArgument())
    JOS.attributeObject("defaultArg", [=] {
      Visit(
#if LLVM_VERSION_MAJOR >= 19
            D->getDefaultArgument().getArgument(), SourceRange(),
#else
            D->getDefaultArgument(), SourceRange(),
#endif
            D->getDefaultArgStorage().getInheritedFrom(),
            D->defaultArgumentWasInherited() ? "inherited from" : "previous");
    });
}

void JSONNodeDumper::VisitTemplateTemplateParmDecl(
    const TemplateTemplateParmDecl *D) {
  VisitNamedDecl(D);
  JOS.attribute("depth", D->getDepth());
  JOS.attribute("index", D->getIndex());
  attributeOnlyIfTrue("isParameterPack", D->isParameterPack());

  if (D->hasDefaultArgument()) {
    const auto *From = D->getDefaultArgStorage().getInheritedFrom();
    JOS.attributeObject("defaultArg", [=] {
      Visit(D->getDefaultArgument().getArgument(),
            From ? From->getSourceRange() : SourceRange(),
            From,
            D->defaultArgumentWasInherited() ? "inherited from" : "previous");
    });
  }
}
#if LLVM_VERSION_MAJOR >= 18
#define LINKAGE_SPEC_LANGUAGE_IDS_C LinkageSpecLanguageIDs::C
#define LINKAGE_SPEC_LANGUAGE_IDS_CXX LinkageSpecLanguageIDs::CXX
#else
#define LINKAGE_SPEC_LANGUAGE_IDS_C LinkageSpecDecl::lang_c
#define LINKAGE_SPEC_LANGUAGE_IDS_CXX LinkageSpecDecl::lang_cxx
#endif

void JSONNodeDumper::VisitLinkageSpecDecl(const LinkageSpecDecl *LSD) {
  StringRef Lang;
  switch (LSD->getLanguage()) {
  case LINKAGE_SPEC_LANGUAGE_IDS_C: Lang = "C"; break;
  case LINKAGE_SPEC_LANGUAGE_IDS_CXX: Lang = "C++"; break;
  }
  JOS.attribute("language", Lang);
  attributeOnlyIfTrue("hasBraces", LSD->hasBraces());
}

void JSONNodeDumper::VisitAccessSpecDecl(const AccessSpecDecl *ASD) {
  JOS.attribute("access", createAccessSpecifier(ASD->getAccess()));
}

void JSONNodeDumper::VisitFriendDecl(const FriendDecl *FD) {
  if (const TypeSourceInfo *T = FD->getFriendType())
    JOS.attribute("type", createQualType(T->getType()));
}

void JSONNodeDumper::VisitObjCIvarDecl(const ObjCIvarDecl *D) {
  VisitNamedDecl(D);
  JOS.attribute("type", createQualType(D->getType()));
  attributeOnlyIfTrue("synthesized", D->getSynthesize());
  switch (D->getAccessControl()) {
  case ObjCIvarDecl::None: JOS.attribute("access", "none"); break;
  case ObjCIvarDecl::Private: JOS.attribute("access", "private"); break;
  case ObjCIvarDecl::Protected: JOS.attribute("access", "protected"); break;
  case ObjCIvarDecl::Public: JOS.attribute("access", "public"); break;
  case ObjCIvarDecl::Package: JOS.attribute("access", "package"); break;
  }
}

void JSONNodeDumper::VisitObjCMethodDecl(const ObjCMethodDecl *D) {
  VisitNamedDecl(D);
  JOS.attribute("returnType", createQualType(D->getReturnType()));
  JOS.attribute("instance", D->isInstanceMethod());
  attributeOnlyIfTrue("variadic", D->isVariadic());
}

void JSONNodeDumper::VisitObjCTypeParamDecl(const ObjCTypeParamDecl *D) {
  VisitNamedDecl(D);
  JOS.attribute("type", createQualType(D->getUnderlyingType()));
  attributeOnlyIfTrue("bounded", D->hasExplicitBound());
  switch (D->getVariance()) {
  case ObjCTypeParamVariance::Invariant:
    break;
  case ObjCTypeParamVariance::Covariant:
    JOS.attribute("variance", "covariant");
    break;
  case ObjCTypeParamVariance::Contravariant:
    JOS.attribute("variance", "contravariant");
    break;
  }
}

void JSONNodeDumper::VisitObjCCategoryDecl(const ObjCCategoryDecl *D) {
  VisitNamedDecl(D);
  JOS.attribute("interface", createBareDeclRef(D->getClassInterface()));
  JOS.attribute("implementation", createBareDeclRef(D->getImplementation()));

  llvm::json::Array Protocols;
  for (const auto* P : D->protocols())
    Protocols.push_back(createBareDeclRef(P));
  if (!Protocols.empty())
    JOS.attribute("protocols", std::move(Protocols));
}

void JSONNodeDumper::VisitObjCCategoryImplDecl(const ObjCCategoryImplDecl *D) {
  VisitNamedDecl(D);
  JOS.attribute("interface", createBareDeclRef(D->getClassInterface()));
  JOS.attribute("categoryDecl", createBareDeclRef(D->getCategoryDecl()));
}

void JSONNodeDumper::VisitObjCProtocolDecl(const ObjCProtocolDecl *D) {
  VisitNamedDecl(D);

  llvm::json::Array Protocols;
  for (const auto *P : D->protocols())
    Protocols.push_back(createBareDeclRef(P));
  if (!Protocols.empty())
    JOS.attribute("protocols", std::move(Protocols));
}

void JSONNodeDumper::VisitObjCInterfaceDecl(const ObjCInterfaceDecl *D) {
  VisitNamedDecl(D);
  JOS.attribute("super", createBareDeclRef(D->getSuperClass()));
  JOS.attribute("implementation", createBareDeclRef(D->getImplementation()));

  llvm::json::Array Protocols;
  for (const auto* P : D->protocols())
    Protocols.push_back(createBareDeclRef(P));
  if (!Protocols.empty())
    JOS.attribute("protocols", std::move(Protocols));
}

void JSONNodeDumper::VisitObjCImplementationDecl(
    const ObjCImplementationDecl *D) {
  VisitNamedDecl(D);
  JOS.attribute("super", createBareDeclRef(D->getSuperClass()));
  JOS.attribute("interface", createBareDeclRef(D->getClassInterface()));
}

void JSONNodeDumper::VisitObjCCompatibleAliasDecl(
    const ObjCCompatibleAliasDecl *D) {
  VisitNamedDecl(D);
  JOS.attribute("interface", createBareDeclRef(D->getClassInterface()));
}

void JSONNodeDumper::VisitObjCPropertyDecl(const ObjCPropertyDecl *D) {
  VisitNamedDecl(D);
  JOS.attribute("type", createQualType(D->getType()));
  // We do not care about objective C code
}

void JSONNodeDumper::VisitObjCPropertyImplDecl(const ObjCPropertyImplDecl *D) {
  VisitNamedDecl(D->getPropertyDecl());
  JOS.attribute("implKind", D->getPropertyImplementation() ==
                                    ObjCPropertyImplDecl::Synthesize
                                ? "synthesize"
                                : "dynamic");
  JOS.attribute("propertyDecl", createBareDeclRef(D->getPropertyDecl()));
  JOS.attribute("ivarDecl", createBareDeclRef(D->getPropertyIvarDecl()));
}

void JSONNodeDumper::VisitBlockDecl(const BlockDecl *D) {
  attributeOnlyIfTrue("variadic", D->isVariadic());
  attributeOnlyIfTrue("capturesThis", D->capturesCXXThis());
}

void JSONNodeDumper::VisitObjCEncodeExpr(const ObjCEncodeExpr *OEE) {
  JOS.attribute("encodedType", createQualType(OEE->getEncodedType()));
}

void JSONNodeDumper::VisitObjCMessageExpr(const ObjCMessageExpr *OME) {
  std::string Str;
  llvm::raw_string_ostream OS(Str);

  OME->getSelector().print(OS);
  JOS.attribute("selector", OS.str());
  // We do not care about objective C
}

void JSONNodeDumper::VisitObjCBoxedExpr(const ObjCBoxedExpr *OBE) {
  if (const ObjCMethodDecl *MD = OBE->getBoxingMethod()) {
    std::string Str;
    llvm::raw_string_ostream OS(Str);

    MD->getSelector().print(OS);
    JOS.attribute("selector", OS.str());
  }
}

void JSONNodeDumper::VisitObjCSelectorExpr(const ObjCSelectorExpr *OSE) {
  std::string Str;
  llvm::raw_string_ostream OS(Str);

  OSE->getSelector().print(OS);
  JOS.attribute("selector", OS.str());
}

void JSONNodeDumper::VisitObjCProtocolExpr(const ObjCProtocolExpr *OPE) {
  JOS.attribute("protocol", createBareDeclRef(OPE->getProtocol()));
}

void JSONNodeDumper::VisitObjCPropertyRefExpr(const ObjCPropertyRefExpr *OPRE) {
  if (OPRE->isImplicitProperty()) {
    JOS.attribute("propertyKind", "implicit");
    if (const ObjCMethodDecl *MD = OPRE->getImplicitPropertyGetter())
      JOS.attribute("getter", createBareDeclRef(MD));
    if (const ObjCMethodDecl *MD = OPRE->getImplicitPropertySetter())
      JOS.attribute("setter", createBareDeclRef(MD));
  } else {
    JOS.attribute("propertyKind", "explicit");
    JOS.attribute("property", createBareDeclRef(OPRE->getExplicitProperty()));
  }

  attributeOnlyIfTrue("isSuperReceiver", OPRE->isSuperReceiver());
  attributeOnlyIfTrue("isMessagingGetter", OPRE->isMessagingGetter());
  attributeOnlyIfTrue("isMessagingSetter", OPRE->isMessagingSetter());
}

void JSONNodeDumper::VisitObjCSubscriptRefExpr(
    const ObjCSubscriptRefExpr *OSRE) {
  JOS.attribute("subscriptKind",
                OSRE->isArraySubscriptRefExpr() ? "array" : "dictionary");

  if (const ObjCMethodDecl *MD = OSRE->getAtIndexMethodDecl())
    JOS.attribute("getter", createBareDeclRef(MD));
  if (const ObjCMethodDecl *MD = OSRE->setAtIndexMethodDecl())
    JOS.attribute("setter", createBareDeclRef(MD));
}

void JSONNodeDumper::VisitObjCIvarRefExpr(const ObjCIvarRefExpr *OIRE) {
  JOS.attribute("decl", createBareDeclRef(OIRE->getDecl()));
  attributeOnlyIfTrue("isFreeIvar", OIRE->isFreeIvar());
  JOS.attribute("isArrow", OIRE->isArrow());
}

void JSONNodeDumper::VisitObjCBoolLiteralExpr(const ObjCBoolLiteralExpr *OBLE) {
  JOS.attribute("value", OBLE->getValue() ? "__objc_yes" : "__objc_no");
}

void JSONNodeDumper::VisitDeclRefExpr(const DeclRefExpr *DRE) {
  JOS.attribute("referencedDecl", createBareDeclRef(DRE->getDecl()));
  if (DRE->getDecl() != DRE->getFoundDecl())
    JOS.attribute("foundReferencedDecl",
                  createBareDeclRef(DRE->getFoundDecl()));
  switch (DRE->isNonOdrUse()) {
  case NOUR_None: break;
  case NOUR_Unevaluated: JOS.attribute("nonOdrUseReason", "unevaluated"); break;
  case NOUR_Constant: JOS.attribute("nonOdrUseReason", "constant"); break;
  case NOUR_Discarded: JOS.attribute("nonOdrUseReason", "discarded"); break;
  }
}

void JSONNodeDumper::VisitPredefinedExpr(const PredefinedExpr *PE) {
  JOS.attribute("name", PredefinedExpr::getIdentKindName(PE->getIdentKind()));
}

void JSONNodeDumper::VisitUnaryOperator(const UnaryOperator *UO) {
  JOS.attribute("isPostfix", UO->isPostfix());
  JOS.attribute("opcode", UnaryOperator::getOpcodeStr(UO->getOpcode()));
  if (!UO->canOverflow())
    JOS.attribute("canOverflow", false);
}

void JSONNodeDumper::VisitBinaryOperator(const BinaryOperator *BO) {
  JOS.attribute("opcode", BinaryOperator::getOpcodeStr(BO->getOpcode()));
}

void JSONNodeDumper::VisitCompoundAssignOperator(
    const CompoundAssignOperator *CAO) {
  VisitBinaryOperator(CAO);
  JOS.attribute("computeLHSType", createQualType(CAO->getComputationLHSType()));
  JOS.attribute("computeResultType",
                createQualType(CAO->getComputationResultType()));
}

void JSONNodeDumper::VisitMemberExpr(const MemberExpr *ME) {
  // Note, we always write this Boolean field because the information it conveys
  // is critical to understanding the AST node.
  ValueDecl *VD = ME->getMemberDecl();
  JOS.attribute("name", VD && VD->getDeclName() ? VD->getNameAsString() : "");
  JOS.attribute("isArrow", ME->isArrow());
  JOS.attribute("referencedMemberDecl", createPointerRepresentation(VD));
  switch (ME->isNonOdrUse()) {
  case NOUR_None: break;
  case NOUR_Unevaluated: JOS.attribute("nonOdrUseReason", "unevaluated"); break;
  case NOUR_Constant: JOS.attribute("nonOdrUseReason", "constant"); break;
  case NOUR_Discarded: JOS.attribute("nonOdrUseReason", "discarded"); break;
  }
}
#if LLVM_VERSION_MAJOR >= 18
#define CXX_NEW_INITIALIZATION_STYLE_NONE CXXNewInitializationStyle::None
#define CXX_NEW_INITIALIZATION_STYLE_PARENS CXXNewInitializationStyle::Parens
#define CXX_NEW_INITIALIZATION_STYLE_BRACES CXXNewInitializationStyle::Braces
#else
#define CXX_NEW_INITIALIZATION_STYLE_NONE CXXNewExpr::NoInit
#define CXX_NEW_INITIALIZATION_STYLE_PARENS CXXNewExpr::CallInit
#define CXX_NEW_INITIALIZATION_STYLE_BRACES CXXNewExpr::ListInit
#endif
void JSONNodeDumper::VisitCXXNewExpr(const CXXNewExpr *NE) {
  attributeOnlyIfTrue("isGlobal", NE->isGlobalNew());
  attributeOnlyIfTrue("isArray", NE->isArray());
  attributeOnlyIfTrue("isPlacement", NE->getNumPlacementArgs() != 0);
  switch (NE->getInitializationStyle()) {
  case CXX_NEW_INITIALIZATION_STYLE_NONE: break;
  case CXX_NEW_INITIALIZATION_STYLE_PARENS: JOS.attribute("initStyle", "call"); break;
  case CXX_NEW_INITIALIZATION_STYLE_BRACES: JOS.attribute("initStyle", "list"); break;
  }
  if (const FunctionDecl *FD = NE->getOperatorNew())
    JOS.attribute("operatorNewDecl", createBareDeclRef(FD));
  if (const FunctionDecl *FD = NE->getOperatorDelete())
    JOS.attribute("operatorDeleteDecl", createBareDeclRef(FD));
}
void JSONNodeDumper::VisitCXXDeleteExpr(const CXXDeleteExpr *DE) {
  attributeOnlyIfTrue("isGlobal", DE->isGlobalDelete());
  attributeOnlyIfTrue("isArray", DE->isArrayForm());
  attributeOnlyIfTrue("isArrayAsWritten", DE->isArrayFormAsWritten());
  if (const FunctionDecl *FD = DE->getOperatorDelete())
    JOS.attribute("operatorDeleteDecl", createBareDeclRef(FD));
}

void JSONNodeDumper::VisitCXXThisExpr(const CXXThisExpr *TE) {
  attributeOnlyIfTrue("implicit", TE->isImplicit());
}

void JSONNodeDumper::VisitCastExpr(const CastExpr *CE) {
  JOS.attribute("castKind", CE->getCastKindName());
  llvm::json::Array Path = createCastPath(CE);
  if (!Path.empty())
    JOS.attribute("path", std::move(Path));
  // FIXME: This may not be useful information as it can be obtusely gleaned
  // from the inner[] array.
  if (const NamedDecl *ND = CE->getConversionFunction())
    JOS.attribute("conversionFunc", createBareDeclRef(ND));
}

void JSONNodeDumper::VisitImplicitCastExpr(const ImplicitCastExpr *ICE) {
  VisitCastExpr(ICE);
  attributeOnlyIfTrue("isPartOfExplicitCast", ICE->isPartOfExplicitCast());
}

void JSONNodeDumper::VisitCallExpr(const CallExpr *CE) {
  attributeOnlyIfTrue("adl", CE->usesADL());
}

void JSONNodeDumper::VisitUnaryExprOrTypeTraitExpr(
    const UnaryExprOrTypeTraitExpr *TTE) {
  switch (TTE->getKind()) {
#if LLVM_VERSION_MAJOR >= 18
  case UETT_DataSizeOf: JOS.attribute("name", "data_sizeof"); break;
  case UETT_VectorElements: JOS.attribute("name", "vec_elements"); break;
#endif
#if LLVM_VERSION_MAJOR >= 19
  case UETT_PtrAuthTypeDiscriminator:
    JOS.attribute("name", "__builtin_ptrauth_type_discriminator"); break;
#endif
#if LLVM_VERSION_MAJOR >= 21
  case UETT_CountOf: JOS.attribute("name", "_Countof"); break;
#endif
  case UETT_SizeOf: JOS.attribute("name", "sizeof"); break;
  case UETT_AlignOf: JOS.attribute("name", "alignof"); break;
  case UETT_VecStep:  JOS.attribute("name", "vec_step"); break;
  case UETT_PreferredAlignOf:  JOS.attribute("name", "__alignof"); break;
  case UETT_OpenMPRequiredSimdAlign:
    JOS.attribute("name", "__builtin_omp_required_simd_align"); break;
  }
  if (TTE->isArgumentType())
    JOS.attribute("argType", createQualType(TTE->getArgumentType()));
}

void JSONNodeDumper::VisitSizeOfPackExpr(const SizeOfPackExpr *SOPE) {
  VisitNamedDecl(SOPE->getPack());
}

void JSONNodeDumper::VisitUnresolvedLookupExpr(
    const UnresolvedLookupExpr *ULE) {
  JOS.attribute("usesADL", ULE->requiresADL());
  JOS.attribute("name", ULE->getName().getAsString());

  JOS.attributeArray("lookups", [this, ULE] {
    for (const NamedDecl *D : ULE->decls())
      JOS.value(createBareDeclRef(D));
  });
}

void JSONNodeDumper::VisitAddrLabelExpr(const AddrLabelExpr *ALE) {
  JOS.attribute("name", ALE->getLabel()->getName());
  JOS.attribute("labelDeclId", createPointerRepresentation(ALE->getLabel()));
}

void JSONNodeDumper::VisitCXXTypeidExpr(const CXXTypeidExpr *CTE) {
  if (CTE->isTypeOperand()) {
    QualType Unadjusted = CTE->getTypeOperandSourceInfo()->getType();
    JOS.attribute("typeArg", createQualType(Unadjusted));
  }
}

void JSONNodeDumper::VisitConstantExpr(const ConstantExpr *CE) {
  if (CE->getResultAPValueKind() != APValue::None) {
    std::string Str;
    llvm::raw_string_ostream OS(Str);
    CE->getAPValueResult().printPretty(OS, *Context, CE->getType());
    JOS.attribute("value", OS.str());
  }
}

void JSONNodeDumper::VisitInitListExpr(const InitListExpr *ILE) {
  if (const FieldDecl *FD = ILE->getInitializedFieldInUnion())
    JOS.attribute("field", createBareDeclRef(FD));
}

void JSONNodeDumper::VisitGenericSelectionExpr(
    const GenericSelectionExpr *GSE) {
  attributeOnlyIfTrue("resultDependent", GSE->isResultDependent());
}

void JSONNodeDumper::VisitCXXUnresolvedConstructExpr(
    const CXXUnresolvedConstructExpr *UCE) {
  if (UCE->getType() != UCE->getTypeAsWritten())
    JOS.attribute("typeAsWritten", createQualType(UCE->getTypeAsWritten()));
  attributeOnlyIfTrue("list", UCE->isListInitialization());
}
#if LLVM_VERSION_MAJOR >= 18
#define CXX_CONSTRUCTION_KIND_COMPLETE CXXConstructionKind::Complete
#define CXX_CONSTRUCTION_KIND_NON_VIRTUAL CXXConstructionKind::NonVirtualBase
#define CXX_CONSTRUCTION_KIND_VIRTUAL CXXConstructionKind::VirtualBase
#define CXX_CONSTRUCTION_KIND_DELEGATING CXXConstructionKind::Delegating
#else
#define CXX_CONSTRUCTION_KIND_COMPLETE CXXConstructExpr::CK_Complete
#define CXX_CONSTRUCTION_KIND_NON_VIRTUAL CXXConstructExpr::CK_NonVirtualBase
#define CXX_CONSTRUCTION_KIND_VIRTUAL CXXConstructExpr::CK_VirtualBase
#define CXX_CONSTRUCTION_KIND_DELEGATING CXXConstructExpr::CK_Delegating
#endif

void JSONNodeDumper::VisitCXXConstructExpr(const CXXConstructExpr *CE) {
  CXXConstructorDecl *Ctor = CE->getConstructor();
  JOS.attribute("ctorType", createQualType(Ctor->getType()));
  attributeOnlyIfTrue("elidable", CE->isElidable());
  attributeOnlyIfTrue("list", CE->isListInitialization());
  attributeOnlyIfTrue("initializer_list", CE->isStdInitListInitialization());
  attributeOnlyIfTrue("zeroing", CE->requiresZeroInitialization());
  attributeOnlyIfTrue("hadMultipleCandidates", CE->hadMultipleCandidates());

  switch (CE->getConstructionKind()) {
  case CXX_CONSTRUCTION_KIND_COMPLETE:
    JOS.attribute("constructionKind", "complete");
    break;
  case CXX_CONSTRUCTION_KIND_DELEGATING:
    JOS.attribute("constructionKind", "delegating");
    break;
  case CXX_CONSTRUCTION_KIND_NON_VIRTUAL:
    JOS.attribute("constructionKind", "non-virtual base");
    break;
  case CXX_CONSTRUCTION_KIND_VIRTUAL:
    JOS.attribute("constructionKind", "virtual base");
    break;
  }
}

void JSONNodeDumper::VisitExprWithCleanups(const ExprWithCleanups *EWC) {
    attributeOnlyIfTrue("cleanupsHaveSideEffects",
                        EWC->cleanupsHaveSideEffects());
    if (EWC->getNumObjects()) {
        JOS.attributeArray("cleanups", [this, EWC] {
        for (const ExprWithCleanups::CleanupObject &CO : EWC->getObjects())
            if (auto *BD = CO.dyn_cast<BlockDecl *>()) {
            JOS.value(createBareDeclRef(BD));
            } else if (auto *CLE = CO.dyn_cast<CompoundLiteralExpr *>()) {
            llvm::json::Object Obj;
            Obj["id"] = createPointerRepresentation(CLE);
            Obj["kind"] = CLE->getStmtClassName();
            JOS.value(std::move(Obj));
            } else {
            llvm_unreachable("unexpected cleanup object type");
            }
        });
    }
}

void JSONNodeDumper::VisitCXXBindTemporaryExpr(
    const CXXBindTemporaryExpr *BTE) {
  const CXXTemporary *Temp = BTE->getTemporary();
  JOS.attribute("temp", createPointerRepresentation(Temp));
  if (const CXXDestructorDecl *Dtor = Temp->getDestructor())
    JOS.attribute("dtor", createBareDeclRef(Dtor));
}

void JSONNodeDumper::VisitMaterializeTemporaryExpr(
    const MaterializeTemporaryExpr *MTE) {
  if (const ValueDecl *VD = MTE->getExtendingDecl())
    JOS.attribute("extendingDecl", createBareDeclRef(VD));

  switch (MTE->getStorageDuration()) {
  case SD_Automatic:
    JOS.attribute("storageDuration", "automatic");
    break;
  case SD_Dynamic:
    JOS.attribute("storageDuration", "dynamic");
    break;
  case SD_FullExpression:
    JOS.attribute("storageDuration", "full expression");
    break;
  case SD_Static:
    JOS.attribute("storageDuration", "static");
    break;
  case SD_Thread:
    JOS.attribute("storageDuration", "thread");
    break;
  }

  attributeOnlyIfTrue("boundToLValueRef", MTE->isBoundToLvalueReference());
}

void JSONNodeDumper::VisitCXXDependentScopeMemberExpr(
    const CXXDependentScopeMemberExpr *DSME) {
  JOS.attribute("isArrow", DSME->isArrow());
  JOS.attribute("member", DSME->getMember().getAsString());
  attributeOnlyIfTrue("hasTemplateKeyword", DSME->hasTemplateKeyword());
  attributeOnlyIfTrue("hasExplicitTemplateArgs",
                      DSME->hasExplicitTemplateArgs());

  if (DSME->getNumTemplateArgs()) {
    JOS.attributeArray("explicitTemplateArgs", [DSME, this] {
      for (const TemplateArgumentLoc &TAL : DSME->template_arguments())
        JOS.object(
            [&TAL, this] { Visit(TAL.getArgument(), TAL.getSourceRange()); });
    });
  }
}

void JSONNodeDumper::VisitDependentScopeDeclRefExpr(
    const DependentScopeDeclRefExpr *DSDRE) {
  JOS.attribute("name", DSDRE->getDeclName().getAsString());

#if LLVM_VERSION_MAJOR >= 22
  if (NestedNameSpecifier NNS = DSDRE->getQualifier()) {
    std::string Q;
    llvm::raw_string_ostream SOS(Q);
    NNS.print(SOS, PrintPolicy);
    JOS.attribute("nestedNameSpecifier", Q);
  }
#else
  if (const NestedNameSpecifier *NNS = DSDRE->getQualifier()) {
    std::string Q;
    llvm::raw_string_ostream SOS(Q);
    NNS->print(SOS, PrintPolicy);
    JOS.attribute("nestedNameSpecifier", Q);
  }
#endif

  attributeOnlyIfTrue("hasTemplateKeyword", DSDRE->hasTemplateKeyword());
  attributeOnlyIfTrue("hasExplicitTemplateArgs",
                      DSDRE->hasExplicitTemplateArgs());

  if (DSDRE->getNumTemplateArgs()) {
    JOS.attributeArray("explicitTemplateArgs", [DSDRE, this] {
      for (const TemplateArgumentLoc &TAL : DSDRE->template_arguments())
        JOS.object(
            [&TAL, this] { Visit(TAL.getArgument(), TAL.getSourceRange()); });
    });
  }
}

void JSONNodeDumper::VisitIntegerLiteral(const IntegerLiteral *IL) {
   llvm::SmallString<16> Buffer;
   IL->getValue().toString(Buffer,
                           /*Radix=*/10, IL->getType()->isSignedIntegerType());
   JOS.attribute("value", Buffer);
}
void JSONNodeDumper::VisitCharacterLiteral(const CharacterLiteral *CL) {
  // FIXME: This should probably print the character literal as a string,
  // rather than as a numerical value. It would be nice if the behavior matched
  // what we do to print a string literal; right now, it is impossible to tell
  // the difference between 'a' and L'a' in C from the JSON output.
  JOS.attribute("value", CL->getValue());
}
void JSONNodeDumper::VisitFixedPointLiteral(const FixedPointLiteral *FPL) {
  JOS.attribute("value", FPL->getValueAsString(/*Radix=*/10));
}
void JSONNodeDumper::VisitFloatingLiteral(const FloatingLiteral *FL) {
  JOS.attribute("value", FL->getValueAsApproximateDouble());
}
void JSONNodeDumper::VisitStringLiteral(const StringLiteral *SL) {
  std::string Buffer;
  llvm::raw_string_ostream SS(Buffer);
  SL->outputString(SS);
  JOS.attribute("value", SS.str());
}
void JSONNodeDumper::VisitCXXBoolLiteralExpr(const CXXBoolLiteralExpr *BLE) {
  JOS.attribute("value", BLE->getValue());
}

void JSONNodeDumper::VisitIfStmt(const IfStmt *IS) {
  attributeOnlyIfTrue("hasInit", IS->hasInitStorage());
  attributeOnlyIfTrue("hasVar", IS->hasVarStorage());
  attributeOnlyIfTrue("hasElse", IS->hasElseStorage());
  attributeOnlyIfTrue("isConstexpr", IS->isConstexpr());
}

void JSONNodeDumper::VisitSwitchStmt(const SwitchStmt *SS) {
  attributeOnlyIfTrue("hasInit", SS->hasInitStorage());
  attributeOnlyIfTrue("hasVar", SS->hasVarStorage());
}
void JSONNodeDumper::VisitCaseStmt(const CaseStmt *CS) {
  attributeOnlyIfTrue("isGNURange", CS->caseStmtIsGNURange());
}

void JSONNodeDumper::VisitLabelStmt(const LabelStmt *LS) {
  JOS.attribute("name", LS->getName());
  JOS.attribute("declId", createPointerRepresentation(LS->getDecl()));
}
void JSONNodeDumper::VisitGotoStmt(const GotoStmt *GS) {
  JOS.attribute("targetLabelDeclId",
                createPointerRepresentation(GS->getLabel()));
}

void JSONNodeDumper::VisitWhileStmt(const WhileStmt *WS) {
  attributeOnlyIfTrue("hasVar", WS->hasVarStorage());
}

void JSONNodeDumper::VisitGCCAsmStmt(const GCCAsmStmt *AS) {
  attributeOnlyIfTrue("isVolatile", AS->isVolatile());
  attributeOnlyIfTrue("isSimple", AS->isSimple());

#if LLVM_VERSION_MAJOR >= 21
  JOS.attribute("asmString", AS->getAsmString());
#else
  if (const StringLiteral *S = AS->getAsmString())
    JOS.attribute("asmString", S->getString());
#endif

  JOS.attribute("numOutputs", AS->getNumOutputs());
  JOS.attribute("numInputs", AS->getNumInputs());

  // Per-operand constraints (outputs first, then inputs), in the same order
  // that operand expressions appear in `inner`.
  JOS.attributeArray("constraints", [AS, this] {
    for (unsigned i = 0, n = AS->getNumOutputs(); i != n; ++i)
      JOS.value(AS->getOutputConstraint(i));
    for (unsigned i = 0, n = AS->getNumInputs(); i != n; ++i)
      JOS.value(AS->getInputConstraint(i));
  });

  if (AS->getNumClobbers() > 0) {
    JOS.attributeArray("clobbers", [AS, this] {
      for (unsigned i = 0, n = AS->getNumClobbers(); i != n; ++i)
        JOS.value(AS->getClobber(i));
    });
  }
}

void JSONNodeDumper::VisitObjCAtCatchStmt(const ObjCAtCatchStmt* OACS) {
  // FIXME: it would be nice for the ASTNodeTraverser would handle the catch
  // parameter the same way for C++ and ObjC rather. In this case, C++ gets a
  // null child node and ObjC gets no child node.
  attributeOnlyIfTrue("isCatchAll", OACS->getCatchParamDecl() == nullptr);
}

void JSONNodeDumper::VisitNullTemplateArgument(const TemplateArgument &TA) {
  JOS.attribute("isNull", true);
}
void JSONNodeDumper::VisitTypeTemplateArgument(const TemplateArgument &TA) {
  JOS.attribute("type", createQualType(TA.getAsType()));
}
void JSONNodeDumper::VisitDeclarationTemplateArgument(
    const TemplateArgument &TA) {
  JOS.attribute("decl", createBareDeclRef(TA.getAsDecl()));
}
void JSONNodeDumper::VisitNullPtrTemplateArgument(const TemplateArgument &TA) {
  JOS.attribute("isNullptr", true);
}
void JSONNodeDumper::VisitIntegralTemplateArgument(const TemplateArgument &TA) {
  JOS.attribute("value", TA.getAsIntegral().getSExtValue());
}
void JSONNodeDumper::VisitTemplateTemplateArgument(const TemplateArgument &TA) {
  std::string Name;
  llvm::raw_string_ostream SOS(Name);
  TA.getAsTemplate().print(SOS, PrintPolicy);
  JOS.attribute("name", Name);
}
void JSONNodeDumper::VisitTemplateExpansionTemplateArgument(
    const TemplateArgument &TA) {
  std::string Name;
  llvm::raw_string_ostream SOS(Name);
  TA.getAsTemplateOrTemplatePattern().print(SOS, PrintPolicy);
  JOS.attribute("name", Name);
  JOS.attribute("isExpansion", true);
}
void JSONNodeDumper::VisitExpressionTemplateArgument(
    const TemplateArgument &TA) {
  JOS.attribute("isExpr", true);
  if (const Expr *E = TA.getAsExpr())
    JOS.attributeObject("inner", [E, this] { Visit(E); });
}
void JSONNodeDumper::VisitPackTemplateArgument(const TemplateArgument &TA) {
  JOS.attribute("isPack", true);
  JOS.attributeArray("inner", [&TA, this] {
    for (const TemplateArgument &Elt : TA.pack_elements())
      JOS.object([&Elt, this] { Visit(Elt); });
  });
}

StringRef JSONNodeDumper::getCommentCommandName(unsigned CommandID) const {
  if (Traits)
    return Traits->getCommandInfo(CommandID)->Name;
  if (const comments::CommandInfo *Info =
          comments::CommandTraits::getBuiltinCommandInfo(CommandID))
    return Info->Name;
  return "<invalid>";
}

void JSONNodeDumper::visitTextComment(const comments::TextComment *C,
                                      const comments::FullComment *) {
  // do not emit code for comments
}

void JSONNodeDumper::visitInlineCommandComment(
    const comments::InlineCommandComment *C, const comments::FullComment *) {
  // do not emit code for comments
}

void JSONNodeDumper::visitHTMLStartTagComment(
    const comments::HTMLStartTagComment *C, const comments::FullComment *) {
  JOS.attribute("name", C->getTagName());
  attributeOnlyIfTrue("selfClosing", C->isSelfClosing());
  attributeOnlyIfTrue("malformed", C->isMalformed());

  llvm::json::Array Attrs;
  for (unsigned I = 0, E = C->getNumAttrs(); I < E; ++I)
    Attrs.push_back(
        {{"name", C->getAttr(I).Name}, {"value", C->getAttr(I).Value}});

  if (!Attrs.empty())
    JOS.attribute("attrs", std::move(Attrs));
}

void JSONNodeDumper::visitHTMLEndTagComment(
    const comments::HTMLEndTagComment *C, const comments::FullComment *) {
  JOS.attribute("name", C->getTagName());
}

void JSONNodeDumper::visitBlockCommandComment(
    const comments::BlockCommandComment *C, const comments::FullComment *) {
  JOS.attribute("name", getCommentCommandName(C->getCommandID()));

  llvm::json::Array Args;
  for (unsigned I = 0, E = C->getNumArgs(); I < E; ++I)
    Args.push_back(C->getArgText(I));

  if (!Args.empty())
    JOS.attribute("args", std::move(Args));
}
#if LLVM_VERSION_MAJOR >= 18
#define PARAM_COMMAND_PASS_DIRECTION comments::ParamCommandPassDirection
#else
#define PARAM_COMMAND_PASS_DIRECTION comments::ParamCommandComment
#endif
void JSONNodeDumper::visitParamCommandComment(
    const comments::ParamCommandComment *C, const comments::FullComment *FC) {
  switch (C->getDirection()) {
  case PARAM_COMMAND_PASS_DIRECTION::In:
    JOS.attribute("direction", "in");
    break;
  case PARAM_COMMAND_PASS_DIRECTION::Out:
    JOS.attribute("direction", "out");
    break;
  case PARAM_COMMAND_PASS_DIRECTION::InOut:
    JOS.attribute("direction", "in,out");
    break;
  }
  attributeOnlyIfTrue("explicit", C->isDirectionExplicit());

  if (C->hasParamName())
    JOS.attribute("param", C->isParamIndexValid() ? C->getParamName(FC)
                                                  : C->getParamNameAsWritten());

  if (C->isParamIndexValid() && !C->isVarArgParam())
    JOS.attribute("paramIdx", C->getParamIndex());
}

void JSONNodeDumper::visitTParamCommandComment(
    const comments::TParamCommandComment *C, const comments::FullComment *FC) {
  if (C->hasParamName())
    JOS.attribute("param", C->isPositionValid() ? C->getParamName(FC)
                                                : C->getParamNameAsWritten());
  if (C->isPositionValid()) {
    llvm::json::Array Positions;
    for (unsigned I = 0, E = C->getDepth(); I < E; ++I)
      Positions.push_back(C->getIndex(I));

    if (!Positions.empty())
      JOS.attribute("positions", std::move(Positions));
  }
}

void JSONNodeDumper::visitVerbatimBlockComment(
    const comments::VerbatimBlockComment *C, const comments::FullComment *) {
  JOS.attribute("name", getCommentCommandName(C->getCommandID()));
  JOS.attribute("closeName", C->getCloseName());
}

void JSONNodeDumper::visitVerbatimBlockLineComment(
    const comments::VerbatimBlockLineComment *C,
    const comments::FullComment *) {
  JOS.attribute("text", C->getText());
}

void JSONNodeDumper::visitVerbatimLineComment(
    const comments::VerbatimLineComment *C, const comments::FullComment *) {
  JOS.attribute("text", C->getText());
}

//===----------------------------------------------------------------------===//
// JSONDumper: TU-tail launch-param emission.
//
// After the regular AST walk over a TranslationUnitDecl finishes, append one
// {"kind": "LaunchParam", ...} entry per CUDA launch site (and per warning)
// to TU.inner[]. Expression slots (grid/block/shared_mem/stream/args) carry
// resolved AST subtrees, with synthesis where the source has no real node
// (default-ctor + field stores, escape, default-1 axes).
//===----------------------------------------------------------------------===//

#if LLVM_VERSION_MAJOR >= 20
void JSONDumper::Visit(const Decl *D, bool VisitLocs) {
#else
void JSONDumper::Visit(const Decl *D) {
#endif
  if (D && isa<TranslationUnitDecl>(D)) {
    NodeDumper.AddChild([this, D
#if LLVM_VERSION_MAJOR >= 20
                         , VisitLocs
#endif
                        ] {
      NodeDumper.Visit(D);
      ConstDeclVisitor<JSONDumper>::Visit(D);
      for (const auto *A : D->attrs())
        BaseTraverser::Visit(A);
      if (const comments::FullComment *Comment =
              D->getASTContext().getLocalCommentForDeclUncached(D))
        BaseTraverser::Visit(Comment, Comment);
      dumpDeclContext(cast<DeclContext>(D));
      if (NodeDumper.Opts.LaunchParams)
        emitLaunchParams(D->getASTContext());
#if LLVM_VERSION_MAJOR >= 20
      (void)VisitLocs;
#endif
    });
    return;
  }
#if LLVM_VERSION_MAJOR >= 20
  BaseTraverser::Visit(D, VisitLocs);
#else
  BaseTraverser::Visit(D);
#endif
}

void JSONDumper::emitLaunchParams(ASTContext &Ctx) {
  // The analysis result is local; AddChild queues the per-launch lambdas
  // into Pending and they run *deferred* during the parent's final drain
  // (after this function returns). Capture R/W by value so the lambdas
  // don't end up reading destroyed records — Expr* / FunctionDecl* fields
  // alias into the AST, which outlives this function, so the copy is cheap
  // and safe.
  cuda_launch::LaunchAnalysisResult Result = cuda_launch::analyzeLaunches(Ctx);
  for (auto &R : Result.Launches)
    NodeDumper.AddChild(
        [this, R = std::move(R), &Ctx] { emitLaunchParam(R, Ctx); });
  for (auto &W : Result.Warnings)
    NodeDumper.AddChild(
        [this, W = std::move(W)] { emitLaunchWarning(W); });
}

void JSONDumper::emitLaunchParam(const cuda_launch::LaunchRecord &R,
                                 ASTContext &Ctx) {
  auto &JOS = NodeDumper.JOS;
  JOS.attribute("kind", "LaunchParam");
  JOS.attributeObject("loc", [&] { NodeDumper.writeSourceLocation(R.Loc); });
  JOS.attributeObject("range",
                      [&] { NodeDumper.writeSourceRange(SourceRange(R.Loc)); });
  if (R.LaunchForm == cuda_launch::LaunchRecord::Form::RuntimeAPI)
    JOS.attribute("launch_api", R.LaunchAPI);
  if (R.Kernel)
    JOS.attribute("kernel", NodeDumper.createBareDeclRef(R.Kernel));
  if (R.HostFunction)
    JOS.attribute("host_function",
                  NodeDumper.createBareDeclRef(R.HostFunction));

  if (R.Kernel) {
    if (const TemplateArgumentList *TAL =
            R.Kernel->getTemplateSpecializationArgs()) {
      JOS.attributeArray("template_args", [&] {
        for (unsigned I = 0, N = TAL->size(); I < N; ++I) {
          JOS.objectBegin();
          NodeDumper.Visit(TAL->get(I));
          JOS.objectEnd();
        }
      });
    }
  }

  emitDim3Slot("grid", R.Grid, Ctx);
  emitDim3Slot("block", R.Block, Ctx);
  emitExprSlot("shared_mem", R.SharedMem, Ctx, /*DefaultValue=*/0);
  emitExprSlot("stream", R.Stream, Ctx, /*DefaultValue=*/0);
  // path_condition uses AddSingleChild, which writes an inline named
  // attribute and breaks if a labeled-array slot's lambdas are still
  // pending in the parent — emit it before any labeled-array slots.
  emitPathCondition(R.PathCondition);
  emitConstBindings(R.ConstBindings, Ctx);

  if (R.LaunchForm == cuda_launch::LaunchRecord::Form::RuntimeAPI) {
    JOS.attribute("notes",
                  "cudaLaunchKernel: kernel-arg aggregate not inspected");
    JOS.attributeArray("args", [] {});
  } else {
    for (const Expr *A : R.Args)
      NodeDumper.AddChild("args",
                          [this, A, &Ctx] { emitResolvedExprBody(A, Ctx); });
  }
}

void JSONDumper::emitLaunchWarning(const cuda_launch::LaunchWarning &W) {
  auto &JOS = NodeDumper.JOS;
  JOS.attribute("kind", "LaunchParamWarning");
  JOS.attributeObject("loc", [&] { NodeDumper.writeSourceLocation(W.Loc); });
  JOS.attribute("reason", "unresolved_kernel_callee");
  if (!W.API.empty())
    JOS.attribute("launch_api", W.API);
  if (W.HostFunction)
    JOS.attribute("host_function",
                  NodeDumper.createBareDeclRef(W.HostFunction));
}

void JSONDumper::emitDim3Slot(StringRef Label, const cuda_launch::Dim3Axes &A,
                              ASTContext &Ctx) {
  NodeDumper.AddSingleChild(Label, [this, &A, &Ctx] {
    if (!A.Resolved) {
      // Scalar-fallback: x = original expr (or default 1 if absent),
      // y = z = 1.
      auto &JOS = NodeDumper.JOS;
      JOS.attribute("kind", "CXXConstructExpr");
      JOS.attribute("type", llvm::json::Object{{"qualType", "dim3"}});
      NodeDumper.AddChild([this, &A, &Ctx] {
        if (A.Original)
          emitResolvedExprBody(A.Original, Ctx);
        else
          emitSyntheticIntegerLiteralBody(1);
      });
      NodeDumper.AddChild(
          [this] { emitSyntheticIntegerLiteralBody(1); });
      NodeDumper.AddChild(
          [this] { emitSyntheticIntegerLiteralBody(1); });
      return;
    }
    emitSyntheticDim3CtorBody(A, Ctx);
  });
}

void JSONDumper::emitExprSlot(StringRef Label, const Expr *E, ASTContext &Ctx,
                              int64_t DefaultValue) {
  NodeDumper.AddSingleChild(Label, [this, E, &Ctx, DefaultValue] {
    if (!E) {
      emitSyntheticIntegerLiteralBody(DefaultValue);
      return;
    }
    emitResolvedExprBody(E, Ctx);
  });
}

void JSONDumper::emitResolvedExprBody(const Expr *E, ASTContext &Ctx) {
  if (!E) {
    emitSyntheticIntegerLiteralBody(0);
    return;
  }

  // Strip CXXDefaultArgExpr so the literal default flows through.
  if (const auto *DAE = dyn_cast<CXXDefaultArgExpr>(E))
    E = DAE->getExpr();

  // (1) Const-fold to an IntegerLiteral when possible.
  Expr::EvalResult ER;
  if (!E->getType()->isPointerType() && E->EvaluateAsInt(ER, Ctx) &&
      ER.Val.isInt()) {
    llvm::APSInt I = ER.Val.getInt();
    int64_t V = I.isSigned() ? I.getSExtValue()
                             : static_cast<int64_t>(I.getZExtValue());
    StringRef Ty = E->getType()->isIntegerType() ? "int" : "int";
    emitSyntheticIntegerLiteralBody(V, Ty);
    return;
  }

  // (2) Trivially substitute a local-var DeclRef by its initialiser when the
  // var is initialised once and not address-taken.
  if (const auto *DRE =
          dyn_cast<DeclRefExpr>(E->IgnoreParenImpCasts())) {
    if (const auto *VD = dyn_cast<VarDecl>(DRE->getDecl())) {
      if (VD->isLocalVarDecl() && VD->hasInit() &&
          VD->getType().isConstQualified()) {
        emitResolvedExprBody(VD->getInit()->IgnoreImplicit(), Ctx);
        return;
      }
    }
  }

  // (3) Inline a pure-helper CallExpr by substituting its body for the
  // call. Each argument recursively flows through emitResolvedExprBody,
  // so inner const-folding etc. keep firing. Cycle-guarded.
  if (const auto *CE = dyn_cast<CallExpr>(E->IgnoreParenImpCasts())) {
    if (const Expr *Body = tryInlinePureCall(CE)) {
      const FunctionDecl *FD = CE->getDirectCallee();
      llvm::DenseMap<const VarDecl *, const Expr *> Subst;
      unsigned N = std::min(CE->getNumArgs(), FD->getNumParams());
      for (unsigned I = 0; I < N; ++I)
        Subst[FD->getParamDecl(I)] = CE->getArg(I);
      InliningStack.push_back(FD);
      emitSubstitutedExprBody(Body, Subst, Ctx);
      InliningStack.pop_back();
      return;
    }
  }

  // (4) Fallback: emit the AST subtree as-is.
  emitStmtAsIsInline(E);
}

namespace {

// Reject any expression that's not a pure function of the helper's
// parameters: no CallExpr, no MemberExpr / this, no side-effecting op,
// no DeclRefExpr to anything except this helper's parameters.
class HelperBodyPurityChecker
    : public RecursiveASTVisitor<HelperBodyPurityChecker> {
public:
  explicit HelperBodyPurityChecker(const FunctionDecl *FD) : Owner(FD) {}
  bool Disqualified = false;

  bool VisitCallExpr(CallExpr *) { Disqualified = true; return false; }
  bool VisitCXXOperatorCallExpr(CXXOperatorCallExpr *) {
    Disqualified = true;
    return false;
  }
  bool VisitMemberExpr(MemberExpr *) { Disqualified = true; return false; }
  bool VisitCXXThisExpr(CXXThisExpr *) { Disqualified = true; return false; }
  bool VisitBinaryOperator(BinaryOperator *BO) {
    if (BO->isAssignmentOp() || BO->isCompoundAssignmentOp())
      Disqualified = true;
    return !Disqualified;
  }
  bool VisitUnaryOperator(UnaryOperator *UO) {
    if (UO->isIncrementDecrementOp())
      Disqualified = true;
    return !Disqualified;
  }
  bool VisitDeclRefExpr(DeclRefExpr *DRE) {
    const auto *VD = dyn_cast<VarDecl>(DRE->getDecl());
    if (!VD)
      return true; // function refs etc. — already covered by CallExpr check
    if (VD->getType().isVolatileQualified()) {
      Disqualified = true;
      return false;
    }
    if (const auto *PVD = dyn_cast<ParmVarDecl>(VD)) {
      if (PVD->getDeclContext() == Owner)
        return true;
    }
    Disqualified = true;
    return false;
  }

private:
  const FunctionDecl *Owner;
};

} // namespace

const Expr *JSONDumper::tryInlinePureCall(const CallExpr *CE) {
  if (!CE)
    return nullptr;
  const FunctionDecl *FD = CE->getDirectCallee();
  if (!FD)
    return nullptr;

  // No methods (would need `this` handling; member-fn purity is harder
  // to reason about). No constructors / destructors.
  if (isa<CXXConstructorDecl>(FD) || isa<CXXDestructorDecl>(FD))
    return nullptr;
  if (const auto *MD = dyn_cast<CXXMethodDecl>(FD)) {
    if (MD->isVirtual() || !MD->isStatic())
      return nullptr;
  }

  // Parameters must all be by-value scalars/structs (no ref, no pointer).
  // Pointers are usually dereferenced — non-pure for our purposes.
  for (unsigned I = 0, N = FD->getNumParams(); I < N; ++I) {
    QualType PT = FD->getParamDecl(I)->getType();
    if (PT->isReferenceType() || PT->isPointerType())
      return nullptr;
  }

  // Cycle / re-entry check.
  for (const FunctionDecl *Already : InliningStack)
    if (Already->getCanonicalDecl() == FD->getCanonicalDecl())
      return nullptr;

  const Stmt *Body = FD->getBody();
  if (!Body)
    return nullptr;

  // Body must be { return E; } — a CompoundStmt with exactly one
  // ReturnStmt holding a non-null subexpression.
  const auto *CS = dyn_cast<CompoundStmt>(Body);
  if (!CS || CS->size() != 1)
    return nullptr;
  const auto *RS = dyn_cast<ReturnStmt>(CS->body_front());
  if (!RS)
    return nullptr;
  const Expr *Ret = RS->getRetValue();
  if (!Ret)
    return nullptr;

  HelperBodyPurityChecker PC(FD);
  PC.TraverseStmt(const_cast<Expr *>(Ret));
  if (PC.Disqualified)
    return nullptr;

  return Ret;
}

void JSONDumper::emitSubstitutedExprBody(
    const Expr *E,
    llvm::DenseMap<const VarDecl *, const Expr *> Subst,
    ASTContext &Ctx) {
  if (!E) {
    emitSyntheticIntegerLiteralBody(0);
    return;
  }

  // Substitution check: peel parens / implicit casts to see if the inner
  // is a DeclRefExpr to a substituted parameter. If so, splice in the
  // call-site argument via the regular resolution policy — discarding
  // the surrounding cast/paren is fine because faial walks past
  // ImplicitCastExpr anyway.
  const Expr *Stripped = E->IgnoreParenImpCasts();
  if (const auto *DRE = dyn_cast<DeclRefExpr>(Stripped)) {
    if (const auto *VD = dyn_cast<VarDecl>(DRE->getDecl())) {
      auto It = Subst.find(VD);
      if (It != Subst.end()) {
        emitResolvedExprBody(It->second, Ctx);
        return;
      }
    }
  }

  // Otherwise emit E's attributes inline and recurse children with the
  // same Subst map. Capture Subst by value: AddChild defers, lambdas
  // need their own copy.
  NodeDumper.Visit(E);
  for (const Stmt *Sub : E->children()) {
    if (const auto *SubE = dyn_cast_or_null<Expr>(Sub)) {
      NodeDumper.AddChild([this, SubE, Subst, &Ctx] {
        emitSubstitutedExprBody(SubE, Subst, Ctx);
      });
    } else if (Sub) {
      NodeDumper.AddChild([this, Sub] { emitStmtAsIsInline(Sub); });
    }
  }
}

void JSONDumper::emitAxisChild(const Expr *AxE,
                               const cuda_launch::Dim3Axes &A,
                               StringRef AxisName, ASTContext &Ctx) {
  if (AxE) {
    NodeDumper.AddChild(
        [this, AxE, &Ctx] { emitResolvedExprBody(AxE, Ctx); });
    return;
  }
  if (A.Escaped && !A.VarName.empty()) {
    std::string VarName = A.VarName;
    std::string Axis = AxisName.str();
    NodeDumper.AddChild([this, VarName, Axis] {
      emitSyntheticMemberAxisBody(VarName, Axis);
    });
    return;
  }
  NodeDumper.AddChild([this] { emitSyntheticIntegerLiteralBody(1); });
}

void JSONDumper::emitSyntheticIntegerLiteralBody(int64_t V,
                                                 StringRef TypeName) {
  auto &JOS = NodeDumper.JOS;
  JOS.attribute("kind", "IntegerLiteral");
  JOS.attribute("type", llvm::json::Object{{"qualType", TypeName.str()}});
  JOS.attribute("valueCategory", "prvalue");
  JOS.attribute("value", std::to_string(V));
}

void JSONDumper::emitSyntheticDim3CtorBody(const cuda_launch::Dim3Axes &A,
                                           ASTContext &Ctx) {
  auto &JOS = NodeDumper.JOS;
  JOS.attribute("kind", "CXXConstructExpr");
  JOS.attribute("type", llvm::json::Object{{"qualType", "dim3"}});
  JOS.attribute("valueCategory", "prvalue");
  emitAxisChild(A.X, A, "x", Ctx);
  emitAxisChild(A.Y, A, "y", Ctx);
  emitAxisChild(A.Z, A, "z", Ctx);
}

void JSONDumper::emitSyntheticMemberAxisBody(StringRef VarName,
                                             StringRef AxisName) {
  auto &JOS = NodeDumper.JOS;
  JOS.attribute("kind", "MemberExpr");
  JOS.attribute("type", llvm::json::Object{{"qualType", "unsigned int"}});
  JOS.attribute("valueCategory", "lvalue");
  JOS.attribute("name", AxisName.str());
  std::string VarNameOwned = VarName.str();
  NodeDumper.AddChild([this, VarNameOwned = std::move(VarNameOwned)] {
    auto &JOS = NodeDumper.JOS;
    JOS.attribute("kind", "DeclRefExpr");
    JOS.attribute("type", llvm::json::Object{{"qualType", "dim3"}});
    JOS.attribute("valueCategory", "lvalue");
    JOS.attributeObject("referencedDecl", [&] {
      JOS.attribute("kind", "VarDecl");
      JOS.attribute("name", VarNameOwned);
      JOS.attribute("type", llvm::json::Object{{"qualType", "dim3"}});
    });
  });
}

void JSONDumper::emitStmtAsIsInline(const Stmt *S) {
  NodeDumper.Visit(S);
  if (!S)
    return;
  for (const Stmt *Sub : S->children())
    BaseTraverser::Visit(Sub);
}

void JSONDumper::emitConstBindings(
    llvm::ArrayRef<cuda_launch::LaunchRecord::ConstBinding> Bindings,
    ASTContext &Ctx) {
  if (Bindings.empty())
    return;
  // Wrap in a single named slot so the streamer's labeled-array machinery
  // (which only handles one labeled slot per parent) doesn't clash with
  // the launch's `args` slot. Consumers iterate via `inner`.
  std::vector<cuda_launch::LaunchRecord::ConstBinding> Owned(Bindings.begin(),
                                                             Bindings.end());
  NodeDumper.AddSingleChild(
      "const_bindings", [this, Owned = std::move(Owned), &Ctx] {
        auto &JOS = NodeDumper.JOS;
        JOS.attribute("kind", "ConstBindings");
        for (const auto &B : Owned) {
          NodeDumper.AddChild([this, B, &Ctx] {
            auto &JOS = NodeDumper.JOS;
            JOS.attribute("kind", "ConstBinding");
            JOS.attribute("name", B.Decl->getNameAsString());
            JOS.attribute("type",
                          llvm::json::Object{
                              {"qualType", B.Decl->getType().getAsString()}});
            NodeDumper.AddChild([this, Init = B.Init, &Ctx] {
              emitResolvedExprBody(Init->IgnoreImplicit(), Ctx);
            });
          });
        }
      });
}

void JSONDumper::emitPathCondition(
    llvm::ArrayRef<cuda_launch::LaunchRecord::PathConjunct> Conjuncts) {
  if (Conjuncts.empty())
    return;
  // Copy the conjuncts vector into the lambda so the deferred &&-chain
  // synthesis sees stable storage even after the surrounding analysis
  // result has been freed.
  std::vector<cuda_launch::LaunchRecord::PathConjunct> Owned(Conjuncts.begin(),
                                                             Conjuncts.end());
  NodeDumper.AddSingleChild(
      "path_condition", [this, Owned = std::move(Owned)] {
        if (Owned.size() == 1)
          emitConjunctChild(Owned.front());
        else
          emitSyntheticAndChainBody(Owned);
      });
}

void JSONDumper::emitSyntheticAndChainBody(
    llvm::ArrayRef<cuda_launch::LaunchRecord::PathConjunct> Conjuncts) {
  // Left-associative `&&` chain: emit the body of the outermost
  // BinaryOperator. The first child is the && over Conjuncts[0..N-2]
  // (recursively); the second child is Conjuncts[N-1].
  auto &JOS = NodeDumper.JOS;
  JOS.attribute("kind", "BinaryOperator");
  JOS.attribute("type", llvm::json::Object{{"qualType", "bool"}});
  JOS.attribute("valueCategory", "prvalue");
  JOS.attribute("opcode", "&&");

  cuda_launch::LaunchRecord::PathConjunct Last = Conjuncts.back();
  if (Conjuncts.size() == 2) {
    cuda_launch::LaunchRecord::PathConjunct First = Conjuncts.front();
    NodeDumper.AddChild([this, First] { emitConjunctChild(First); });
    NodeDumper.AddChild([this, Last] { emitConjunctChild(Last); });
    return;
  }
  std::vector<cuda_launch::LaunchRecord::PathConjunct> Init(
      Conjuncts.begin(), Conjuncts.end() - 1);
  NodeDumper.AddChild([this, Init = std::move(Init)] {
    emitSyntheticAndChainBody(Init);
  });
  NodeDumper.AddChild([this, Last] { emitConjunctChild(Last); });
}

void JSONDumper::emitConjunctChild(
    const cuda_launch::LaunchRecord::PathConjunct &PC) {
  if (PC.Negated) {
    emitSyntheticUnaryNotBody(PC.Cond);
    return;
  }
  emitStmtAsIsInline(PC.Cond);
}

void JSONDumper::emitSyntheticUnaryNotBody(const Expr *Sub) {
  auto &JOS = NodeDumper.JOS;
  JOS.attribute("kind", "UnaryOperator");
  JOS.attribute("type", llvm::json::Object{{"qualType", "bool"}});
  JOS.attribute("valueCategory", "prvalue");
  JOS.attribute("isPostfix", false);
  JOS.attribute("opcode", "!");
  NodeDumper.AddChild([this, Sub] { emitStmtAsIsInline(Sub); });
}
