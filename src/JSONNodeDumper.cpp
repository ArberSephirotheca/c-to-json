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
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecordLayout.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Lex/Lexer.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/Support/SaveAndRestore.h"
#if LLVM_VERSION_MAJOR >= 17
#include "llvm/ADT/Twine.h"
#endif
using namespace clang;

void JSONNodeDumper::Visit(const concepts::Requirement *R) {
   if (!R)
     return;
  
   switch (R->getKind()) {
   case concepts::Requirement::RK_Type:
     OB.attribute("kind", "TypeRequirement");
     break;
   case concepts::Requirement::RK_Simple:
     OB.attribute("kind", "SimpleRequirement");
     break;
   case concepts::Requirement::RK_Compound:
     OB.attribute("kind", "CompoundRequirement");
     break;
   case concepts::Requirement::RK_Nested:
     OB.attribute("kind", "NestedRequirement");
     break;
   }
  
   if (auto *ER = dyn_cast<concepts::ExprRequirement>(R))
     attributeOnlyIfTrue("noexcept", ER->hasNoexceptRequirement());
  
   attributeOnlyIfTrue("isDependent", R->isDependent());
   if (!R->isDependent())
     OB.attribute("satisfied", R->isSatisfied());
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
  OB.attribute("kind", AttrName);
  OB.attributeObject("range", [A, this] { writeSourceRange(A->getRange()); });
  attributeOnlyIfTrue("inherited", A->isInherited());
  attributeOnlyIfTrue("implicit", A->isImplicit());

  std::string buffer;
  llvm::raw_string_ostream tmp(buffer);
  A->printPretty(tmp, PrintPolicy);
  tmp.flush(); // Ensure buffer gets the contents of the stream
  OB.attribute("value", buffer);

  // FIXME: it would be useful for us to output the spelling kind as well as
  // the actual spelling. This would allow us to distinguish between the
  // various attribute syntaxes, but we don't currently track that information
  // within the AST.
  OB.attribute("spelling", A->getSpelling());

  InnerAttrVisitor::Visit(A);
}

void JSONNodeDumper::Visit(const Stmt *S) {
  if (!S)
    return;

  dumpId(S);
  OB.attribute("kind", S->getStmtClassName());
  OB.attributeObject("range",
                      [S, this] { writeSourceRange(S->getSourceRange()); });

  if (const auto *E = dyn_cast<Expr>(S)) {
    writeQualType("type", E->getType());
  }
  InnerStmtVisitor::Visit(S);
}

void JSONNodeDumper::Visit(const Type *T) {
  dumpId(T);
  // A null type reaches here from the traverser: VisitUsingShadowDecl hands it
  // TypeDecl::getTypeForDecl(), which is null for a typedef whose TypedefType
  // was never built -- `using ::intmax_t;` in the bundled <cstdint>, say. Every
  // accessor below would dereference it. Upstream's dumper guards the same way.
  if (!T)
    return;
  OB.attribute("kind", (llvm::Twine(T->getTypeClassName()) + "Type").str());
  writeQualType("type", QualType(T, 0), /*Desugar*/ false);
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
  OB.attribute("kind", "QualType");
  writeQualType("type", T);
}

#if LLVM_VERSION_MAJOR >= 19
void JSONNodeDumper::Visit(TypeLoc TL) {
  if (TL.isNull())
    return;
  OB.attribute("kind",
                (llvm::Twine(TL.getTypeLocClass() == TypeLoc::Qualified
                                 ? "Qualified"
                                 : TL.getTypePtr()->getTypeClassName()) +
                 "TypeLoc")
                    .str());
  writeQualType("type", QualType(TL.getType()), /*Desugar=*/false);
  OB.attributeObject("range",
                      [TL, this] { writeSourceRange(TL.getSourceRange()); });
}
#endif

void JSONNodeDumper::Visit(const Decl *D) {
  dumpId(D);

  if (!D)
    return;
  Context = &D->getASTContext();

  OB.attribute("kind", (llvm::Twine(D->getDeclKindName()) + "Decl").str());
  OB.attributeObject("loc",
                      [D, this] { writeSourceLocation(D->getLocation()); });
  OB.attributeObject("range",
                      [D, this] { writeSourceRange(D->getSourceRange()); });
  attributeOnlyIfTrue("isImplicit", D->isImplicit());
  attributeOnlyIfTrue("isInvalid", D->isInvalidDecl());

  if (D->isUsed())
    OB.attribute("isUsed", true);
  else if (D->isThisDeclarationReferenced())
    OB.attribute("isReferenced", true);

  InnerDeclVisitor::Visit(D);
}

void JSONNodeDumper::Visit(const comments::Comment *C,
                           const comments::FullComment *FC) {
  if (!C)
    return;

  dumpId(C);
  OB.attribute("kind", C->getCommentKindName());
  OB.attributeObject("loc",
                      [C, this] { writeSourceLocation(C->getLocation()); });
  OB.attributeObject("range",
                      [C, this] { writeSourceRange(C->getSourceRange()); });

  InnerCommentVisitor::visit(C, FC);
}

// What kind of thing a template argument is, as a tag to switch on. Every
// argument node calls itself a TemplateArgument, so without this the kind has
// to be recovered from which of the sibling attributes happens to be present
// -- a rule the consumer has to restate, and one that reads a `name` written
// for a template argument as if it were the `name` of a declaration argument.
static const char *templateArgKind(const TemplateArgument &TA) {
  switch (TA.getKind()) {
  case TemplateArgument::Null: return "null";
  case TemplateArgument::Type: return "type";
  case TemplateArgument::Declaration: return "declaration";
  case TemplateArgument::NullPtr: return "nullPtr";
  case TemplateArgument::Integral: return "integral";
  case TemplateArgument::Template: return "template";
  case TemplateArgument::TemplateExpansion: return "templateExpansion";
  case TemplateArgument::Expression: return "expression";
  case TemplateArgument::Pack: return "pack";
#if LLVM_VERSION_MAJOR >= 18
  case TemplateArgument::StructuralValue: return "structuralValue";
#endif
  }
  return nullptr;
}

void JSONNodeDumper::Visit(const TemplateArgument &TA, SourceRange R,
                           const Decl *From, StringRef Label) {
  OB.attribute("kind", "TemplateArgument");
  if (const char *K = templateArgKind(TA))
    OB.attribute("argKind", K);
  if (R.isValid())
    OB.attributeObject("range", [R, this] { writeSourceRange(R); });

  if (From)
    writeBareDeclRefAsAttribute(Label.empty() ? "fromDecl" : Label, From);

  InnerTemplateArgVisitor::Visit(TA);
}

void JSONNodeDumper::Visit(const CXXCtorInitializer *Init) {
  OB.attribute("kind", "CXXCtorInitializer");
  if (Init->isAnyMemberInitializer())
    writeBareDeclRefAsAttribute("anyInit", Init->getAnyMember());
  else if (Init->isBaseInitializer())
    writeQualType("baseInit", QualType(Init->getBaseClass(), 0));
  else if (Init->isDelegatingInitializer())
    writeQualType("delegatingInit", Init->getTypeSourceInfo()->getType());
  else
    llvm_unreachable("Unknown initializer type");
}

void JSONNodeDumper::Visit(const OMPClause *C) {}

#if LLVM_VERSION_MAJOR >= 19
void JSONNodeDumper::Visit(const OpenACCClause *C) {}
#endif

void JSONNodeDumper::Visit(const BlockDecl::Capture &C) {
  OB.attribute("kind", "Capture");
  attributeOnlyIfTrue("byref", C.isByRef());
  attributeOnlyIfTrue("nested", C.isNested());
  if (C.getVariable())
    writeBareDeclRefAsAttribute("var", C.getVariable());
}

void JSONNodeDumper::Visit(const GenericSelectionExpr::ConstAssociation &A) {
  OB.attribute("associationKind", A.getTypeSourceInfo() ? "case" : "default");
  attributeOnlyIfTrue("selected", A.isSelected());
}

void JSONNodeDumper::writeBareSourceLocation(SourceLocation Loc) {
  if (!SM)
    return;
  PresumedLoc Presumed = SM->getPresumedLoc(Loc);

  // Ported to the abstract backend. Casts to int64_t disambiguate between
  // the int64_t and uint64_t attribute overloads when the source value is
  // an `unsigned`.
  if (Presumed.isValid()) {
    OB.attribute("file", Presumed.getFilename());
    OB.attribute("line", static_cast<int64_t>(Presumed.getLine()));
    OB.attribute("col", static_cast<int64_t>(Presumed.getColumn()));
    LastLocFilename = Presumed.getFilename();
    LastLocLine = Presumed.getLine();
  } else {
    OB.attribute("file", "<invalid>");
    OB.attribute("line", static_cast<int64_t>(0));
    OB.attribute("col", static_cast<int64_t>(0));
  }
}

void JSONNodeDumper::writeSourceLocation(SourceLocation Loc) {
  if (!SM)
    return;
  // Always emit the expansion location flat. The previous spellingLoc /
  // expansionLoc wrapper for macro-derived locations had no reader: faial
  // only ever wants the expansion-side file/line/col, and the macro-vs-not
  // distinction (carried by the wrapper plus isMacroArgExpansion) was
  // unused. Flattening saves one nested object plus a full file/line/col
  // triple per macro location.
  writeBareSourceLocation(SM->getExpansionLoc(Loc));
}

void JSONNodeDumper::writeSourceRange(SourceRange R) {
  OB.attributeObject("begin",
                     [R, this] { writeSourceLocation(R.getBegin()); });
  OB.attributeObject("end", [R, this] { writeSourceLocation(R.getEnd()); });
}

void JSONNodeDumper::dumpId(const void *Ptr) {
  if (Opts.PrintId) {
    OB.attribute("id", createPointerRepresentation(Ptr));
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


// The name clang spells for a record whose tag is anonymous: `(lambda at
// f.cu:4:17)` for a closure, `Buf` for `typedef struct { ... } Buf;`. Empty
// for every other declaration, including an anonymous record that is neither.
//
// Such a record has no DeclName, so the usual name path writes nothing, yet
// the rest of the dump already says one of the above -- in every spelling of
// its type, and in its implicit members where the language has them. Writing
// it puts the record, its methods and the values of its type in one
// vocabulary.
//
// For a closure that spelling is also the only thing that identifies it: two
// lambdas written in one function share their kind, their enclosing scopes,
// and, at one signature, their members' types, so nothing but the location
// separates them. TagDecl::printName is what TypePrinter calls to write the
// head of a record type, so the two agree by construction.
//
// A closure and nothing else, because for an unnamed struct they do not
// agree: it can only be written elaborated, so its type reads `struct
// (unnamed at f.c:11:1)` while printName gives `(unnamed struct at
// f.c:11:1)`, and a name that does not match the spelling of the type is the
// mismatch this is here to close. Before LLVM 16 the spelling lived in
// TypePrinter rather than in printName; there a closure keeps the empty name
// it has always had.
static std::string anonRecordName(const Decl *D,
                                  const PrintingPolicy &Policy) {
  const auto *RD = dyn_cast<RecordDecl>(D);
  if (!RD || RD->getDeclName())
    return {};
#if LLVM_VERSION_MAJOR >= 16
  if (const auto *CRD = dyn_cast<CXXRecordDecl>(RD); CRD && CRD->isLambda()) {
    std::string S;
    llvm::raw_string_ostream OS(S);
    RD->printName(OS, Policy);
    return S;
  }
#endif
  if (const TypedefNameDecl *TND = RD->getTypedefNameForAnonDecl())
    return TND->getNameAsString();
  return {};
}

void JSONNodeDumper::writeBareDeclRef(const Decl *D) {
  dumpId(D);
  if (!D)
    return;

  OB.attribute("kind", (llvm::Twine(D->getDeclKindName()) + "Decl").str());
  if (const auto *ND = dyn_cast<NamedDecl>(D)) {
    // Mirrors VisitRecordDecl, so a bare reference to a record with an
    // anonymous tag reports the name its definition does rather than the
    // empty string.
    std::string Name = anonRecordName(D, PrintPolicy);
    OB.attribute("name", Name.empty() ? ND->getDeclName().getAsString() : Name);
  }
  if (const auto *VD = dyn_cast<ValueDecl>(D))
    writeQualType("type", VD->getType());
  if (const auto *FD = dyn_cast<FunctionDecl>(D)) {
    writeCanonicalFunctionType(FD);
    writeQualifier(FD, ScopeSpelling::Name);
  }
  // A call to the compiler's operator= and one to a user-provided operator=
  // with the same parameters otherwise look alike at the call site; only the
  // first is a member-wise copy. Same fields and convention as the method's
  // own node (VisitDecl, VisitFunctionDecl).
  if (const auto *MD = dyn_cast<CXXMethodDecl>(D)) {
    attributeOnlyIfTrue("isImplicit", MD->isImplicit());
    if (MD->isDefaulted())
      OB.attribute("explicitlyDefaulted",
                   MD->isDeleted() ? "deleted" : "default");
  }
  // A reference to `S::value` and one to a local `value` otherwise carry the
  // same kind and name, and a consumer reads the first as the second. The
  // qualifier tells a member or a namespace variable apart from anything
  // else, and the flag tells a local apart from a file-scope variable, whose
  // qualifier is empty too.
  if (const auto *VD = dyn_cast<VarDecl>(D)) {
    writeQualifier(VD, ScopeSpelling::Name);
    attributeOnlyIfTrue("isLocalVarDeclOrParm", VD->isLocalVarDeclOrParm());
  }
}

void JSONNodeDumper::writeCanonicalFunctionType(const FunctionDecl *FD) {
  writeQualType("canonicalType", FD->getType().getCanonicalType(),
                /*Desugar=*/false);
}

// The name of one component of a qualified name, without the template
// argument list a class template specialisation prints after it. This is the
// part of the spelling that names an entity; qualifierComponent below adds the
// arguments back.
static std::string qualifierComponentName(const DeclContext *DC,
                                          const PrintingPolicy &Policy) {
  std::string S;
  llvm::raw_string_ostream OS(S);
  if (const auto *Spec = dyn_cast<ClassTemplateSpecializationDecl>(DC)) {
    OS << Spec->getName();
  } else if (const auto *ND = dyn_cast<NamespaceDecl>(DC)) {
    if (ND->isAnonymousNamespace())
      OS << "(anonymous namespace)";
    else
      OS << *ND;
  } else if (const auto *RD = dyn_cast<RecordDecl>(DC)) {
    // A closure, and a record a typedef names, are spelled the way their type
    // is spelled rather than as printNestedNameSpecifier's `(anonymous
    // class)`. That string names no particular class: two lambdas written in
    // one function produce two closures that share it, and share their
    // canonical type as well, so their operator() declarations were
    // indistinguishable -- while the types of their values already differed,
    // each carrying the location it was written at. This puts the declaration
    // side in the same words. Anything else anonymous keeps
    // printNestedNameSpecifier's spelling, which is what its type says too.
    if (std::string Anon = anonRecordName(RD, Policy); !Anon.empty())
      OS << Anon;
    else if (!RD->getIdentifier())
      OS << "(anonymous " << RD->getKindName() << ')';
    else
      OS << *RD;
  } else {
    OS << *cast<NamedDecl>(DC);
  }
  return S;
}

// One component of a qualified name, spelled as clang spells it in
// NamedDecl::printNestedNameSpecifier. Kept deliberately in step with that
// function so a consumer comparing our array against a name clang printed
// elsewhere sees the same strings.
static std::string qualifierComponent(const DeclContext *DC,
                                      const PrintingPolicy &Policy) {
  std::string S = qualifierComponentName(DC, Policy);
  if (const auto *Spec = dyn_cast<ClassTemplateSpecializationDecl>(DC)) {
    llvm::raw_string_ostream OS(S);
    // Written with the parameter list, which is what makes an argument left
    // to its default go unprinted -- see writeTemplateArgs, whose structured
    // list keeps it.
    printTemplateArgumentList(
        OS, Spec->getTemplateArgs().asArray(), Policy,
        Spec->getSpecializedTemplate()->getTemplateParameters());
  }
  return S;
}

void JSONNodeDumper::writeTemplateArgument(const TemplateArgument &TA,
                                          SourceRange R, const Decl *From,
                                          StringRef Label) {
  llvm::SaveAndRestore<bool> Own(WriteArgumentContents, true);
  Visit(TA, R, From, Label);
}

void JSONNodeDumper::writeTemplateArgs(ArrayRef<TemplateArgument> Args,
                                       StringRef Key) {
  OB.attributeArrayN(Key, Args.size(), [&] {
    for (const TemplateArgument &TA : Args)
      OB.object([&TA, this] { writeTemplateArgument(TA); });
  });
}

void JSONNodeDumper::writeQualifierPart(const DeclContext *DC) {
  OB.attribute("name", qualifierComponentName(DC, PrintPolicy));
  if (const auto *Spec = dyn_cast<ClassTemplateSpecializationDecl>(DC))
    writeTemplateArgs(Spec->getTemplateArgs().asArray());
}

void JSONNodeDumper::writeQualifier(const Decl *D, ScopeSpelling Spelling) {
  const DeclContext *Ctx = D->getDeclContext();
  // A declaration written directly in a function body has no qualified name
  // to speak of. printNestedNameSpecifier gives up here and so do we.
  if (!Ctx || Ctx->isFunctionOrMethod())
    return;

  // The name declared directly inside the context under consideration, which
  // is what decides whether an inline namespace has to be written out. It
  // advances only when a component is kept, exactly as TypePrinter carries
  // NameInScope through the scopes it skips.
  DeclarationName Inner;
  if (const auto *ND = dyn_cast<NamedDecl>(D))
    Inner = ND->getDeclName();

  llvm::SmallVector<const DeclContext *, 8> Contexts;
  for (; Ctx; Ctx = Ctx->getParent()) {
    // A type name cannot reach out of a function body, so under Type the
    // scopes outside one are not part of the spelling. Under Name they are:
    // printNestedNameSpecifier tests only the immediate context, so a member
    // of a local class keeps the enclosing function as a component.
    if (Spelling == ScopeSpelling::Type && Ctx->isFunctionOrMethod())
      break;

    const auto *ND = dyn_cast<NamedDecl>(Ctx);
    if (!ND)
      continue;

    // The two scopes a type name never mentions. An anonymous namespace has
    // no spelling to mention, and an inline namespace is transparent unless
    // the name is declared in more than one of them -- which is why the
    // question is asked of the name rather than of the namespace alone.
    if (Spelling == ScopeSpelling::Type)
      if (const auto *NS = dyn_cast<NamespaceDecl>(Ctx))
        if (NS->isAnonymousNamespace() ||
            (NS->isInline() && Inner &&
             NS->isRedundantInlineQualifierFor(Inner)))
          continue;

    Contexts.push_back(Ctx);
    Inner = ND->getDeclName();
  }
  if (Contexts.empty())
    return;

  OB.attributeArrayN("qualifier", Contexts.size(), [&] {
    for (const DeclContext *DC : llvm::reverse(Contexts))
      OB.value(qualifierComponent(DC, PrintPolicy));
  });
  OB.attributeArrayN("qualifierParts", Contexts.size(), [&] {
    for (const DeclContext *DC : llvm::reverse(Contexts))
      OB.object([DC, this] { writeQualifierPart(DC); });
  });
}

// Whether a structured object would say anything about this type beyond its
// spelling -- i.e. whether the folding loop below has somewhere to stop that
// carries fields. A type class not named here is either folded through (it is
// sugar over something that is named) or reported as kind + qualType alone.
static bool isModelledType(const Type *T) {
  switch (T->getTypeClass()) {
  case Type::Builtin:
  case Type::Pointer:
  case Type::LValueReference:
  case Type::RValueReference:
  case Type::ConstantArray:
  case Type::IncompleteArray:
  case Type::DependentSizedArray:
  case Type::VariableArray:
  case Type::Record:
  case Type::Enum:
  case Type::Typedef:
  case Type::TemplateTypeParm:
  case Type::InjectedClassName:
  case Type::DependentName:
    return true;
  // Only while it is dependent. A resolved specialisation is sugar over the
  // record it names, and the record is what the consumer is after: keeping
  // both would repeat the template arguments in the same object tree.
  case Type::TemplateSpecialization:
    return T->isDependentType();
  default:
    return false;
  }
}

// The qualifiers as a list on the object they apply to, rather than as words
// in front of a spelling: splitting `const unsigned int` back into a
// qualifier and a type is exactly the parsing a structured type exists to
// remove.
void JSONNodeDumper::writeTypeQualifiers(QualType QT) {
  Qualifiers Q = QT.getQualifiers();
  if (Q.empty())
    return;
  // Collected first because the count is part of the encoding: CBOR writes a
  // definite-length array header from it, so a wrong count is not a cosmetic
  // slip -- the reader stops in the wrong place and every container after it
  // is misaligned.
  llvm::SmallVector<llvm::StringRef, 4> Names;
  if (Q.hasConst())
    Names.push_back("const");
  if (Q.hasVolatile())
    Names.push_back("volatile");
  if (Q.hasRestrict())
    Names.push_back("restrict");
  if (Q.hasAddressSpace())
    Names.push_back(Qualifiers::getAddrSpaceAsString(Q.getAddressSpace()));
  OB.attributeArrayN("qualifiers", Names.size(), [&] {
    for (llvm::StringRef N : Names)
      OB.value(N);
  });
}

void JSONNodeDumper::writeStructuredType(llvm::StringRef Key, QualType QT) {
  // An unqualified builtin is the one type that stays a string, and it is
  // then a name to look up in a fixed table, not a spelling to take apart.
  if (!QT.isNull() && QT.getQualifiers().empty() &&
      isa<BuiltinType>(QT.getTypePtr())) {
    OB.attribute(Key, QualType::getAsString(QT.split(), PrintPolicy));
    return;
  }
  OB.attributeObject(Key, [&] { writeStructuredTypeBody(QT); });
}

void JSONNodeDumper::writeStructuredTypeValue(QualType QT) {
  if (!QT.isNull() && QT.getQualifiers().empty() &&
      isa<BuiltinType>(QT.getTypePtr())) {
    OB.value(QualType::getAsString(QT.split(), PrintPolicy));
    return;
  }
  OB.object([&] { writeStructuredTypeBody(QT); });
}

void JSONNodeDumper::writeStructuredTypeBody(QualType QT) {
  // The spelling as written, kept for display on whatever the type turns out
  // to mean: the fold below moves the structure, never this.
  std::string Spelling = QualType::getAsString(QT.split(), PrintPolicy);

  if (QT.isNull()) {
    OB.attribute("kind", "NullType");
    OB.attribute("qualType", Spelling);
    return;
  }

  // Fold sugar until something with fields, or until there is no sugar left.
  QualType R = QT;
  while (!isModelledType(R.getTypePtr()) && !R.isCanonical()) {
    QualType Next = R.getSingleStepDesugaredType(*Context);
    if (Next == R)
      break;
    R = Next;
  }
  const Type *T = R.getTypePtr();

  OB.attribute("kind", (llvm::Twine(T->getTypeClassName()) + "Type").str());
  OB.attribute("qualType", Spelling);
  writeTypeQualifiers(R);
  attributeOnlyIfTrue("isDependent", T->isDependentType());

  if (const auto *BT = dyn_cast<BuiltinType>(T)) {
    OB.attribute("name", BT->getName(PrintPolicy));
    return;
  }
  if (const auto *PT = dyn_cast<PointerType>(T)) {
    writeStructuredType("pointee", PT->getPointeeType());
    return;
  }
  if (const auto *RT = dyn_cast<ReferenceType>(T)) {
    writeStructuredType("pointee", RT->getPointeeType());
    return;
  }
  if (const auto *AT = dyn_cast<ArrayType>(T)) {
    writeStructuredType("elementType", AT->getElementType());
    if (const auto *CAT = dyn_cast<ConstantArrayType>(AT)) {
      // Signed, as VisitConstantArrayType has always written it; see the
      // FIXME there.
      OB.attribute("size", CAT->getSize().getSExtValue());
      return;
    }
    const Expr *Size = nullptr;
    if (const auto *DSAT = dyn_cast<DependentSizedArrayType>(AT))
      Size = DSAT->getSizeExpr();
    else if (const auto *VAT = dyn_cast<VariableArrayType>(AT))
      Size = VAT->getSizeExpr();
    if (!Size)
      return;
    // The extent of a dependent array is a template parameter far more often
    // than it is anything else, and that case is the one a consumer can act
    // on, so it is reported structurally. Everything else is text, under a
    // name that says text, because the alternative is emitting an expression
    // subtree from inside a type.
    const Expr *E = Size->IgnoreParenImpCasts();
    if (const auto *DRE = dyn_cast<DeclRefExpr>(E)) {
      if (const auto *NTTP =
              dyn_cast<NonTypeTemplateParmDecl>(DRE->getDecl())) {
        OB.attributeObject("sizeExpr", [&] {
          OB.attribute("kind", "NonTypeTemplateParmDecl");
          dumpId(NTTP);
          OB.attribute("name", NTTP->getNameAsString());
          OB.attribute("depth", NTTP->getDepth());
          OB.attribute("index", NTTP->getIndex());
        });
        return;
      }
    }
    std::string S;
    llvm::raw_string_ostream OS(S);
    Size->printPretty(OS, nullptr, PrintPolicy);
    OB.attribute("sizeSpelling", OS.str());
    return;
  }
  if (const auto *TT = dyn_cast<TagType>(T)) {
    // The declaration's own key, flat: the same fields its node carries, so
    // the two are compared as they stand with neither side printed.
    const TagDecl *TD = TT->getDecl();
    std::string Name = anonRecordName(TD, PrintPolicy);
    if (Name.empty())
      Name = TD->getNameAsString();
    if (!Name.empty())
      OB.attribute("name", Name);
    writeQualifier(TD, ScopeSpelling::Type);
    if (const auto *Spec = dyn_cast<ClassTemplateSpecializationDecl>(TD))
      writeTemplateArgs(Spec->getTemplateArgs().asArray());
    if (Opts.PrintId) {
      dumpId(TD);
      // A type names whichever declaration built it, which for a record
      // declared before it is defined is the forward declaration -- a node
      // with no members on it. The definition is where a consumer joining by
      // id has to land.
      if (const TagDecl *Def = TD->getDefinition(); Def && Def != TD)
        OB.attribute("definitionId", createPointerRepresentation(Def));
    }
    return;
  }
  if (const auto *TDT = dyn_cast<TypedefType>(T)) {
    OB.attribute("name", TDT->getDecl()->getNameAsString());
    if (Opts.PrintId)
      dumpId(TDT->getDecl());
    writeStructuredType("desugared", TDT->desugar());
    return;
  }
  if (const auto *TTPT = dyn_cast<TemplateTypeParmType>(T)) {
    if (const IdentifierInfo *II = TTPT->getIdentifier())
      OB.attribute("name", II->getName());
    OB.attribute("depth", TTPT->getDepth());
    OB.attribute("index", TTPT->getIndex());
    attributeOnlyIfTrue("isPack", TTPT->isParameterPack());
    return;
  }
  if (const auto *TST = dyn_cast<TemplateSpecializationType>(T)) {
    std::string S;
    llvm::raw_string_ostream OS(S);
    TST->getTemplateName().print(OS, PrintPolicy);
    OB.attribute("templateName", OS.str());
    if (Opts.PrintId)
      if (const TemplateDecl *Tmpl = TST->getTemplateName().getAsTemplateDecl())
        dumpId(Tmpl);
    writeTemplateArgs(TST->template_arguments());
    return;
  }
#if LLVM_VERSION_MAJOR < 22
  // From LLVM 22 an injected class name IS a TagType, so the branch above has
  // already reported it as the record it names, which is what a consumer
  // wants either way.
  if (const auto *ICNT = dyn_cast<InjectedClassNameType>(T)) {
    writeStructuredType("desugared", ICNT->getInjectedSpecializationType());
    return;
  }
#endif
  if (const auto *DNT = dyn_cast<DependentNameType>(T)) {
#if LLVM_VERSION_MAJOR >= 22
    // A nested-name-specifier is a value from LLVM 22 and a pointer before.
    if (NestedNameSpecifier NNS = DNT->getQualifier()) {
      std::string S;
      llvm::raw_string_ostream OS(S);
      NNS.print(OS, PrintPolicy, /*ResolveTemplateArgs*/ true);
      OB.attribute("qualifier", OS.str());
    }
#else
    if (const NestedNameSpecifier *NNS = DNT->getQualifier()) {
      std::string S;
      llvm::raw_string_ostream OS(S);
      NNS->print(OS, PrintPolicy, /*ResolveTemplateArgs*/ true);
      OB.attribute("qualifier", OS.str());
    }
#endif
    if (const IdentifierInfo *II = DNT->getIdentifier())
      OB.attribute("name", II->getName());
    return;
  }
  // Unmodelled: kind and spelling, and a consumer that does not recognise the
  // kind knows not to look inside rather than having to guess from the text.
}

void JSONNodeDumper::writeQualType(llvm::StringRef Key, QualType QT,
                                   bool Desugar) {
  if (Desugar) {
    writeStructuredType(Key, QT);
    return;
  }
  OB.attribute(Key, QualType::getAsString(QT.split(), PrintPolicy));
}

void JSONNodeDumper::writeBareDeclRefAsAttribute(llvm::StringRef Key,
                                                 const Decl *D) {
  OB.attributeObject(Key, [&] { writeBareDeclRef(D); });
}

void JSONNodeDumper::writeQualTypeValue(QualType QT, bool Desugar) {
  if (Desugar) {
    writeStructuredTypeValue(QT);
    return;
  }
  OB.value(QualType::getAsString(QT.split(), PrintPolicy));
}

void JSONNodeDumper::writeBareDeclRefValue(const Decl *D) {
  OB.object([&] { writeBareDeclRef(D); });
}

void JSONNodeDumper::writeCXXBaseSpecifierValue(const CXXBaseSpecifier &BS) {
  OB.object([&] {
    writeQualType("type", BS.getType());
    OB.attribute("access", createAccessSpecifier(BS.getAccessSpecifier()));
    OB.attribute("writtenAccess",
                 createAccessSpecifier(BS.getAccessSpecifierAsWritten()));
    attributeOnlyIfTrue("isVirtual", BS.isVirtual());
    attributeOnlyIfTrue("isPackExpansion", BS.isPackExpansion());
  });
}

// Helper macros for the C++ record definition-data emit. Both expand into
// `OB.attributeOnlyIfTrue(...)` calls; FIELD1 derives the JSON key from the
// flag's identifier, FIELD2 takes an explicit name. They expect `OB` and
// `RD` to be in scope (member of the enclosing class / parameter of the
// enclosing function).
#define DD_FIELD2(Name, Flag) OB.attributeOnlyIfTrue(Name, RD->Flag())
#define DD_FIELD1(Flag) DD_FIELD2(#Flag, Flag)

namespace {

void writeDefaultCtorDefinitionData(clang::OutputBackend &OB,
                                    const clang::CXXRecordDecl *RD) {
  DD_FIELD2("exists", hasDefaultConstructor);
  DD_FIELD2("nonTrivial", hasNonTrivialDefaultConstructor);
  DD_FIELD2("userProvided", hasUserProvidedDefaultConstructor);
  DD_FIELD2("isConstexpr", hasConstexprDefaultConstructor);
  DD_FIELD2("defaultedIsConstexpr", defaultedDefaultConstructorIsConstexpr);
}

void writeCopyCtorDefinitionData(clang::OutputBackend &OB,
                                 const clang::CXXRecordDecl *RD) {
  DD_FIELD2("simple", hasSimpleCopyConstructor);
  DD_FIELD2("nonTrivial", hasNonTrivialCopyConstructor);
  DD_FIELD2("userDeclared", hasUserDeclaredCopyConstructor);
  DD_FIELD2("hasConstParam", hasCopyConstructorWithConstParam);
  DD_FIELD2("implicitHasConstParam", implicitCopyConstructorHasConstParam);
  DD_FIELD2("needsOverloadResolution",
            needsOverloadResolutionForCopyConstructor);
  if (!RD->needsOverloadResolutionForCopyConstructor())
    DD_FIELD2("defaultedIsDeleted", defaultedCopyConstructorIsDeleted);
}

void writeMoveCtorDefinitionData(clang::OutputBackend &OB,
                                 const clang::CXXRecordDecl *RD) {
  DD_FIELD2("exists", hasMoveConstructor);
  DD_FIELD2("simple", hasSimpleMoveConstructor);
  DD_FIELD2("nonTrivial", hasNonTrivialMoveConstructor);
  DD_FIELD2("userDeclared", hasUserDeclaredMoveConstructor);
  DD_FIELD2("needsOverloadResolution",
            needsOverloadResolutionForMoveConstructor);
  if (!RD->needsOverloadResolutionForMoveConstructor())
    DD_FIELD2("defaultedIsDeleted", defaultedMoveConstructorIsDeleted);
}

void writeCopyAssignDefinitionData(clang::OutputBackend &OB,
                                   const clang::CXXRecordDecl *RD) {
  DD_FIELD2("nonTrivial", hasNonTrivialCopyAssignment);
  DD_FIELD2("hasConstParam", hasCopyAssignmentWithConstParam);
  DD_FIELD2("implicitHasConstParam", implicitCopyAssignmentHasConstParam);
  DD_FIELD2("userDeclared", hasUserDeclaredCopyAssignment);
  DD_FIELD2("needsOverloadResolution",
            needsOverloadResolutionForCopyAssignment);
}

void writeMoveAssignDefinitionData(clang::OutputBackend &OB,
                                   const clang::CXXRecordDecl *RD) {
  DD_FIELD2("exists", hasMoveAssignment);
  DD_FIELD2("simple", hasSimpleMoveAssignment);
  DD_FIELD2("nonTrivial", hasNonTrivialMoveAssignment);
  DD_FIELD2("userDeclared", hasUserDeclaredMoveAssignment);
  DD_FIELD2("needsOverloadResolution",
            needsOverloadResolutionForMoveAssignment);
}

void writeDtorDefinitionData(clang::OutputBackend &OB,
                             const clang::CXXRecordDecl *RD) {
  DD_FIELD2("simple", hasSimpleDestructor);
  DD_FIELD2("irrelevant", hasIrrelevantDestructor);
  DD_FIELD2("nonTrivial", hasNonTrivialDestructor);
  DD_FIELD2("userDeclared", hasUserDeclaredDestructor);
  DD_FIELD2("needsOverloadResolution", needsOverloadResolutionForDestructor);
  if (!RD->needsOverloadResolutionForDestructor())
    DD_FIELD2("defaultedIsDeleted", defaultedDestructorIsDeleted);
}

} // namespace

void JSONNodeDumper::writeCXXRecordDefinitionData(llvm::StringRef Key,
                                                  const CXXRecordDecl *RD) {
  OB.attributeObject(Key, [&] {
    DD_FIELD1(isGenericLambda);
    DD_FIELD1(isLambda);
    DD_FIELD1(isEmpty);
    DD_FIELD1(isAggregate);
    DD_FIELD1(isStandardLayout);
    DD_FIELD1(isTriviallyCopyable);
    DD_FIELD1(isPOD);
    DD_FIELD1(isTrivial);
    DD_FIELD1(isPolymorphic);
    DD_FIELD1(isAbstract);
    DD_FIELD1(isLiteral);
    DD_FIELD1(canPassInRegisters);
    DD_FIELD1(hasUserDeclaredConstructor);
    DD_FIELD1(hasConstexprNonCopyMoveConstructor);
    DD_FIELD1(hasMutableFields);
    DD_FIELD1(hasVariantMembers);
    DD_FIELD2("canConstDefaultInit", allowConstDefaultInit);

    OB.attributeObject("defaultCtor",
                       [&] { writeDefaultCtorDefinitionData(OB, RD); });
    OB.attributeObject("copyCtor",
                       [&] { writeCopyCtorDefinitionData(OB, RD); });
    OB.attributeObject("moveCtor",
                       [&] { writeMoveCtorDefinitionData(OB, RD); });
    OB.attributeObject("copyAssign",
                       [&] { writeCopyAssignDefinitionData(OB, RD); });
    OB.attributeObject("moveAssign",
                       [&] { writeMoveAssignDefinitionData(OB, RD); });
    OB.attributeObject("dtor", [&] { writeDtorDefinitionData(OB, RD); });
  });
}

#undef DD_FIELD1
#undef DD_FIELD2




std::string JSONNodeDumper::createAccessSpecifier(AccessSpecifier AS) {
  switch (AS) {
  case AS_none: return "none";
  case AS_private: return "private";
  case AS_protected: return "protected";
  case AS_public: return "public";
  }
  llvm_unreachable("Unknown access specifier");
}


void JSONNodeDumper::VisitTypedefType(const TypedefType *TT) {
  writeBareDeclRefAsAttribute("decl", TT->getDecl());
}

void JSONNodeDumper::VisitFunctionType(const FunctionType *T) {
  FunctionType::ExtInfo E = T->getExtInfo();
  attributeOnlyIfTrue("noreturn", E.getNoReturn());
  attributeOnlyIfTrue("producesResult", E.getProducesResult());
  if (E.getHasRegParm())
    OB.attribute("regParm", E.getRegParm());
}

void JSONNodeDumper::VisitFunctionProtoType(const FunctionProtoType *T) {
  FunctionProtoType::ExtProtoInfo E = T->getExtProtoInfo();
  attributeOnlyIfTrue("trailingReturn", E.HasTrailingReturn);
  attributeOnlyIfTrue("const", T->isConst());
  attributeOnlyIfTrue("volatile", T->isVolatile());
  attributeOnlyIfTrue("restrict", T->isRestrict());
  attributeOnlyIfTrue("variadic", E.Variadic);
  switch (E.RefQualifier) {
  case RQ_LValue: OB.attribute("refQualifier", "&"); break;
  case RQ_RValue: OB.attribute("refQualifier", "&&"); break;
  case RQ_None: break;
  }
  switch (E.ExceptionSpec.Type) {
  case EST_DynamicNone:
  case EST_Dynamic: {
    OB.attribute("exceptionSpec", "throw");
    OB.attributeArrayN("exceptionTypes", E.ExceptionSpec.Exceptions.size(), [&] {
      for (QualType QT : E.ExceptionSpec.Exceptions)
        writeQualTypeValue(QT);
    });
  } break;
  case EST_MSAny:
    OB.attribute("exceptionSpec", "throw");
    OB.attribute("throwsAny", true);
    break;
  case EST_BasicNoexcept:
    OB.attribute("exceptionSpec", "noexcept");
    break;
  case EST_NoexceptTrue:
  case EST_NoexceptFalse:
    OB.attribute("exceptionSpec", "noexcept");
    OB.attribute("conditionEvaluatesTo",
                E.ExceptionSpec.Type == EST_NoexceptTrue);
    //JOS.attributeWithCall("exceptionSpecExpr",
    //                    [this, E]() { Visit(E.ExceptionSpec.NoexceptExpr); });
    break;
  case EST_NoThrow:
    OB.attribute("exceptionSpec", "nothrow");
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
    OB.attribute("sizeModifier", "*");
    break;
  case ARRAY_SIZE_MODIFIER::Static:
    OB.attribute("sizeModifier", "static");
    break;
  case ARRAY_SIZE_MODIFIER::Normal:
    break;
  }

  std::string Str = AT->getIndexTypeQualifiers().getAsString();
  if (!Str.empty())
    OB.attribute("indexTypeQualifiers", Str);
}

void JSONNodeDumper::VisitConstantArrayType(const ConstantArrayType *CAT) {
  // FIXME: this should use ZExt instead of SExt, but JSON doesn't allow a
  // narrowing conversion to int64_t so it cannot be expressed.
  OB.attribute("size", CAT->getSize().getSExtValue());
  VisitArrayType(CAT);
}

void JSONNodeDumper::VisitDependentSizedExtVectorType(
    const DependentSizedExtVectorType *VT) {
  OB.attributeObject(
      "attrLoc", [VT, this] { writeSourceLocation(VT->getAttributeLoc()); });
}

#if LLVM_VERSION_MAJOR >= 18
#define VECTOR_KIND VectorKind
#else
#define VECTOR_KIND VectorType
#endif

void JSONNodeDumper::VisitVectorType(const VectorType *VT) {
  OB.attribute("numElements", VT->getNumElements());
  switch (VT->getVectorKind()) {
#if LLVM_VERSION_MAJOR >= 18
  case VectorKind::Generic:
#else
  case VectorType::GenericVector:
#endif
    break;
  case VECTOR_KIND::AltiVecVector:
    OB.attribute("vectorKind", "altivec");
    break;
  case VECTOR_KIND::AltiVecPixel:
    OB.attribute("vectorKind", "altivec pixel");
    break;
  case VECTOR_KIND::AltiVecBool:
    OB.attribute("vectorKind", "altivec bool");
    break;
#if LLVM_VERSION_MAJOR >= 18
  case VectorKind::Neon:
#else
  case VectorType::NeonVector:
#endif
    OB.attribute("vectorKind", "neon");
    break;
#if LLVM_VERSION_MAJOR >= 18
  case VectorKind::NeonPoly:
#else
  case VectorType::NeonPolyVector:
#endif
    OB.attribute("vectorKind", "neon poly");
    break;
#if LLVM_VERSION_MAJOR >= 18
  case VectorKind::SveFixedLengthData:
#else
  case VectorType::SveFixedLengthDataVector:
#endif
    OB.attribute("vectorKind", "fixed-length sve data vector");
    break;
#if LLVM_VERSION_MAJOR >= 18
  case VectorKind::SveFixedLengthPredicate:
#else
  case VectorType::SveFixedLengthPredicateVector:
#endif
    OB.attribute("vectorKind", "fixed-length sve predicate vector");
    break;
#if LLVM_VERSION_MAJOR == 17
  case VectorType::RVVFixedLengthDataVector:
    OB.attribute("vectorKind", "fixed-length data vector");
    break;
#endif
#if LLVM_VERSION_MAJOR >= 18
  case VectorKind::RVVFixedLengthData:
    OB.attribute("vectorKind", "fixed-length data vector");
    break;
  case VectorKind::RVVFixedLengthMask:
    OB.attribute("vectorKind", "fixed-length mask vector");
    break;
#if LLVM_VERSION_MAJOR >= 20
  case VectorKind::RVVFixedLengthMask_1:
    OB.attribute("vectorKind", "fixed-length mask 1");
    break;
  case VectorKind::RVVFixedLengthMask_2:
    OB.attribute("vectorKind", "fixed-length mask 2");
    break;
  case VectorKind::RVVFixedLengthMask_4:
    OB.attribute("vectorKind", "fixed-length mask 4");
    break;
#endif
#endif
  }
}

void JSONNodeDumper::VisitUnresolvedUsingType(const UnresolvedUsingType *UUT) {
  writeBareDeclRefAsAttribute("decl", UUT->getDecl());
}

void JSONNodeDumper::VisitUnaryTransformType(const UnaryTransformType *UTT) {
  switch (UTT->getUTTKind()) {
#if LLVM_VERSION_MAJOR >= 16
  case UnaryTransformType::RemoveVolatile:
    OB.attribute("transformKind", "remove_volatile");
    break;
  case UnaryTransformType::RemoveRestrict:
    OB.attribute("transformKind", "remove_restrict");
    break;
  case UnaryTransformType::RemoveReference:
    OB.attribute("transformKind", "remove_reference");
    break;
  case UnaryTransformType::RemovePointer:
    OB.attribute("transformKind", "remove_pointer");
    break;
  case UnaryTransformType::RemoveExtent:
    OB.attribute("transformKind", "remove_extent");
    break;
  case UnaryTransformType::RemoveCVRef:
    OB.attribute("transformKind", "remove_cv_ref");
    break;
  case UnaryTransformType::RemoveCV:
    OB.attribute("transformKind", "remove_cv");
    break;
  case UnaryTransformType::RemoveConst:
    OB.attribute("transformKind", "remove_const");
    break;
  case UnaryTransformType::RemoveAllExtents:
    OB.attribute("transformKind", "remove_all_extents");
    break;
  case UnaryTransformType::MakeUnsigned:
    OB.attribute("transformKind", "make_unsigned");
    break;
  case UnaryTransformType::MakeSigned:
    OB.attribute("transformKind", "make_signed");
    break;
  case UnaryTransformType::Decay:
    OB.attribute("transformKind", "decay");
    break;
  case UnaryTransformType::AddRvalueReference:
    OB.attribute("transformKind", "add_rvalue_reference");
    break;
  case UnaryTransformType::AddPointer:
    OB.attribute("transformKind", "add_pointer");
    break;
  case UnaryTransformType::AddLvalueReference:
    OB.attribute("transformKind", "add_lvalue_reference");
    break;
#endif
  case UnaryTransformType::EnumUnderlyingType:
    OB.attribute("transformKind", "underlying_type");
    break;
  }
}

void JSONNodeDumper::VisitTagType(const TagType *TT) {
  writeBareDeclRefAsAttribute("decl", TT->getDecl());
}

void JSONNodeDumper::VisitTemplateTypeParmType(
    const TemplateTypeParmType *TTPT) {
  OB.attribute("depth", TTPT->getDepth());
  OB.attribute("index", TTPT->getIndex());
  attributeOnlyIfTrue("isPack", TTPT->isParameterPack());
  writeBareDeclRefAsAttribute("decl", TTPT->getDecl());
}

void JSONNodeDumper::VisitAutoType(const AutoType *AT) {
  OB.attribute("undeduced", !AT->isDeduced());
  switch (AT->getKeyword()) {
  case AutoTypeKeyword::Auto:
    OB.attribute("typeKeyword", "auto");
    break;
  case AutoTypeKeyword::DecltypeAuto:
    OB.attribute("typeKeyword", "decltype(auto)");
    break;
  case AutoTypeKeyword::GNUAutoType:
    OB.attribute("typeKeyword", "__auto_type");
    break;
  }
}

void JSONNodeDumper::VisitTemplateSpecializationType(
    const TemplateSpecializationType *TST) {
  attributeOnlyIfTrue("isAlias", TST->isTypeAlias());

  std::string Str;
  llvm::raw_string_ostream OS(Str);
  TST->getTemplateName().print(OS, PrintPolicy);
  OB.attribute("templateName", OS.str());
}

void JSONNodeDumper::VisitInjectedClassNameType(
    const InjectedClassNameType *ICNT) {
  writeBareDeclRefAsAttribute("decl", ICNT->getDecl());
}

void JSONNodeDumper::VisitObjCInterfaceType(const ObjCInterfaceType *OIT) {
  writeBareDeclRefAsAttribute("decl", OIT->getDecl());
}

void JSONNodeDumper::VisitPackExpansionType(const PackExpansionType *PET) {
#if LLVM_VERSION_MAJOR >= 21
  if (UnsignedOrNone N = PET->getNumExpansions())
#elif LLVM_VERSION_MAJOR >= 17
  if (std::optional<unsigned> N = PET->getNumExpansions())
#else
  if (llvm::Optional<unsigned> N = PET->getNumExpansions())
#endif
    OB.attribute("numExpansions", *N);
}

#if LLVM_VERSION_MAJOR < 22
void JSONNodeDumper::VisitElaboratedType(const ElaboratedType *ET) {
  if (const NestedNameSpecifier *NNS = ET->getQualifier()) {
    std::string Str;
    llvm::raw_string_ostream OS(Str);
    NNS->print(OS, PrintPolicy, /*ResolveTemplateArgs*/ true);
    OB.attribute("qualifier", OS.str());
  }
  if (const TagDecl *TD = ET->getOwnedTagDecl())
    writeBareDeclRefAsAttribute("ownedTagDecl", TD);
}
#endif

void JSONNodeDumper::VisitMacroQualifiedType(const MacroQualifiedType *MQT) {
  OB.attribute("macroName", MQT->getMacroIdentifier()->getName());
}

void JSONNodeDumper::VisitMemberPointerType(const MemberPointerType *MPT) {
  attributeOnlyIfTrue("isData", MPT->isMemberDataPointer());
  attributeOnlyIfTrue("isFunction", MPT->isMemberFunctionPointer());
}

void JSONNodeDumper::VisitNamedDecl(const NamedDecl *ND) {
  if (ND && ND->getDeclName())
    OB.attribute("name", ND->getNameAsString());
}

void JSONNodeDumper::VisitTypedefDecl(const TypedefDecl *TD) {
  VisitNamedDecl(TD);
  writeQualType("type", TD->getUnderlyingType());
}

void JSONNodeDumper::VisitTypeAliasDecl(const TypeAliasDecl *TAD) {
  VisitNamedDecl(TAD);
  writeQualType("type", TAD->getUnderlyingType());
}

void JSONNodeDumper::VisitNamespaceDecl(const NamespaceDecl *ND) {
  VisitNamedDecl(ND);
  attributeOnlyIfTrue("isInline", ND->isInline());
#if LLVM_VERSION_MAJOR >= 19
  attributeOnlyIfTrue("isNested", ND->isNested());
  if (!ND->isFirstDecl())
    writeBareDeclRefAsAttribute("originalNamespace", ND->getFirstDecl());
#else
  if (!ND->isOriginalNamespace())
    writeBareDeclRefAsAttribute("originalNamespace",
                                ND->getOriginalNamespace());
#endif
}

void JSONNodeDumper::VisitUsingDirectiveDecl(const UsingDirectiveDecl *UDD) {
  writeBareDeclRefAsAttribute("nominatedNamespace",
                              UDD->getNominatedNamespace());
}

void JSONNodeDumper::VisitNamespaceAliasDecl(const NamespaceAliasDecl *NAD) {
  VisitNamedDecl(NAD);
  writeBareDeclRefAsAttribute("aliasedNamespace",
                              NAD->getAliasedNamespace());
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
  OB.attribute("name", Name);
}

void JSONNodeDumper::VisitUsingShadowDecl(const UsingShadowDecl *USD) {
  writeBareDeclRefAsAttribute("target", USD->getTargetDecl());
}

// --- Global mutability analysis (feat.md: per-global `mutated` flag) ------
//
// A file-scope variable is reported `mutated: false` only when *every*
// reference to it in the translation unit is a provable pure read of its
// value; any reference we cannot prove read-only forces `mutated: true`.
// This is a sound over-approximation: a missed read form only costs
// precision (the global stays symbolic), while defaulting the unknown case
// to a write preserves soundness (never a spurious `mutated: false`).

namespace {

// An lvalue argument reaches parameter `ParamIdx` of `FD` without an
// lvalue-to-rvalue load only when it binds by reference (or is a decayed
// array / escaping pointer). Classify that binding: reference-to-const
// cannot write the argument's storage; a non-const reference may; a
// pointer / array-decay binding lets a writable alias escape. Sound
// direction: false (may write) whenever we can't prove read-only.
static bool paramBindingIsReadOnly(const FunctionDecl *FD, unsigned ParamIdx) {
  if (!FD || ParamIdx >= FD->getNumParams())
    return false; // unknown callee or variadic tail: conservative
  QualType PT = FD->getParamDecl(ParamIdx)->getType();
  if (PT->isReferenceType())
    return PT.getNonReferenceType().isConstQualified();
  // Non-reference parameter binding an lvalue that arrived without a value
  // load (a decayed array or an escaping pointer): stay conservative.
  return false;
}

// True iff this reference to a variable is provably a pure read of its
// value, i.e. it cannot change the variable's storage. Climbs through
// value-preserving / sub-object parents until it reaches an
// lvalue-to-rvalue load (a read) or a context that may write or let the
// address escape. Sound direction: when in doubt, return false.
bool isPureValueRead(const Expr *Ref, ASTContext &Ctx) {
  const Expr *Cur = Ref;
  for (unsigned Steps = 0; Steps < 64; ++Steps) {
    DynTypedNodeList Parents = Ctx.getParents(*Cur);
    if (Parents.empty())
      return false;
    const Stmt *P = Parents[0].get<Stmt>();
    if (!P)
      // Parent is a Decl/Type: e.g. binding to a reference (`int &r = g;`)
      // or a reference-typed return — the alias may write the storage.
      return false;

    if (isa<ParenExpr>(P)) {
      Cur = cast<Expr>(P);
      continue;
    }
    if (const auto *ICE = dyn_cast<ImplicitCastExpr>(P)) {
      if (ICE->getCastKind() == CK_LValueToRValue)
        return true; // value load: a pure read
      // ArrayToPointerDecay / NoOp / DerivedToBase / ...: keep climbing and
      // let the surrounding context decide (e.g. `arr[i]` reads, `arr[i] =`
      // writes, `f(arr)` lets a writable pointer escape).
      Cur = ICE;
      continue;
    }
    if (const auto *ME = dyn_cast<MemberExpr>(P)) {
      // `obj.field` acts on obj's storage; `ptr->field` acts on the pointee,
      // not on ptr, so only climb through the non-arrow, object position.
      if (!ME->isArrow() && ME->getBase() == Cur) {
        Cur = ME;
        continue;
      }
      return false;
    }
    if (const auto *ASE = dyn_cast<ArraySubscriptExpr>(P)) {
      // Element access on the array (not the index, not pointer indexing)
      // acts on the array's storage.
      if (ASE->getBase() == Cur) {
        Cur = ASE;
        continue;
      }
      return false;
    }
    if (isa<UnaryExprOrTypeTraitExpr>(P))
      // sizeof / alignof leave the operand unevaluated: no access at all.
      return true;

    // Bound as a call / constructor argument without a value load: read-only
    // only if the parameter is a reference-to-const (e.g. `std::min(x, g)`).
    if (const auto *Call = dyn_cast<CallExpr>(P)) {
      for (unsigned I = 0, N = Call->getNumArgs(); I < N; ++I)
        if (Call->getArg(I) == Cur) {
          const FunctionDecl *FD = Call->getDirectCallee();
          unsigned ParamIdx = I;
          // For a member operator call, arg 0 is the receiver and the
          // operands start at param 0; a written receiver stays conservative.
          if (isa<CXXOperatorCallExpr>(Call))
            if (const auto *MD = dyn_cast_or_null<CXXMethodDecl>(FD))
              if (MD->isInstance()) {
                if (I == 0)
                  return false;
                ParamIdx = I - 1;
              }
          return paramBindingIsReadOnly(FD, ParamIdx);
        }
      return false; // Cur is the callee expression, or unmatched: conservative
    }
    if (const auto *Ctor = dyn_cast<CXXConstructExpr>(P)) {
      for (unsigned I = 0, N = Ctor->getNumArgs(); I < N; ++I)
        if (Ctor->getArg(I) == Cur)
          return paramBindingIsReadOnly(Ctor->getConstructor(), I);
      return false;
    }

    // Assignment LHS, ++/--, unary &, pass-by-non-const-reference, a
    // non-const method-call receiver, and anything else we don't model are
    // not provable pure reads.
    return false;
  }
  return false;
}

// Records every file-scope variable that has a reference we cannot prove is
// a pure read. Everything it does not insert is, by construction, only ever
// read and therefore safe to treat as immutable.
class GlobalMutationCollector
    : public RecursiveASTVisitor<GlobalMutationCollector> {
public:
  GlobalMutationCollector(ASTContext &Ctx,
                          llvm::DenseSet<const VarDecl *> &Mutated)
      : Ctx(Ctx), Mutated(Mutated) {}

  // CUDA host/kernel bodies commonly live in template instantiations; walk
  // them so a write inside an instantiation is not missed.
  bool shouldVisitTemplateInstantiations() const { return true; }

  bool VisitDeclRefExpr(DeclRefExpr *DRE) {
    const auto *VD = dyn_cast<VarDecl>(DRE->getDecl());
    if (!VD || !VD->isFileVarDecl())
      return true;
    const VarDecl *Canon = VD->getCanonicalDecl();
    if (Mutated.count(Canon))
      return true; // already known mutated
    if (!isPureValueRead(DRE, Ctx))
      Mutated.insert(Canon);
    return true;
  }

private:
  ASTContext &Ctx;
  llvm::DenseSet<const VarDecl *> &Mutated;
};

} // namespace

bool JSONNodeDumper::isGlobalMutated(const VarDecl *VD) {
  if (!MutatedGlobalsComputed) {
    MutatedGlobalsComputed = true;
    ASTContext &Ctx = VD->getASTContext();
    GlobalMutationCollector C(Ctx, MutatedGlobals);
    C.TraverseDecl(Ctx.getTranslationUnitDecl());
  }
  return MutatedGlobals.count(VD->getCanonicalDecl()) != 0;
}

void JSONNodeDumper::VisitVarDecl(const VarDecl *VD) {
  VisitNamedDecl(VD);
  writeQualType("type", VD->getType());

  // As written on this declaration, which for a variable is also the whole
  // answer: a static local and an automatic one differ here and nowhere else
  // in the dump.
  if (StorageClass SC = VD->getStorageClass())
    OB.attribute("storageClass", VarDecl::getStorageClassSpecifierString(SC));

  switch (VD->getTLSKind()) {
  case VarDecl::TLS_Dynamic: OB.attribute("tls", "dynamic"); break;
  case VarDecl::TLS_Static: OB.attribute("tls", "static"); break;
  case VarDecl::TLS_None: break;
  }
  attributeOnlyIfTrue("nrvo", VD->isNRVOVariable());
  attributeOnlyIfTrue("inline", VD->isInline());
  attributeOnlyIfTrue("constexpr", VD->isConstexpr());
  attributeOnlyIfTrue("modulePrivate", VD->isModulePrivate());
  attributeOnlyIfTrue("isParameterPack", VD->isParameterPack());

  // Per-global mutability: emit for every file-scope variable so a consumer
  // can fold the initialiser of an immutable global (whether or not it is
  // `const`) and keep a mutable one symbolic. The flag is a sound
  // over-approximation — when we cannot prove a global is never written, it
  // is `true`. Precedence (see feat.md and its addendum):
  //   1. `volatile` may change outside program control -> always `true`.
  //   2. `const` / `constexpr` are immutable by the language -> `false`.
  //   3. A declaration with no definition in this TU (`extern`) is owned and
  //      possibly written by another TU, which a single-TU tool cannot rule
  //      out -> `true`.
  //   4. Otherwise consult the whole-TU read/write analysis.
  if (VD->isFileVarDecl()) {
    QualType QT = VD->getType();
    bool Mutated;
    if (QT.isVolatileQualified())
      Mutated = true;
    else if (QT.isConstQualified() || VD->isConstexpr())
      Mutated = false;
    else if (VD->hasDefinition() == VarDecl::DeclarationOnly)
      Mutated = true; // extern: defined (and maybe written) in another TU
    else
      Mutated = isGlobalMutated(VD);
    OB.attribute("mutated", Mutated);
  }
}

// The layout clang computed for a record, or null where there is none to ask
// for. Asking anyway is an error rather than a zero: getASTRecordLayout
// asserts on a declaration it cannot lay out, and in a release build lays out
// something meaningless instead.
//
// Three shapes have no layout. A forward declaration has no fields to place.
// A class template's pattern cannot be laid out at all -- the padding and the
// offsets follow the arguments, and two specialisations of one template
// differ in both -- and neither can anything written inside one, which is the
// same fact one scope down; isDependentContext covers both, and each
// specialisation is a record of its own that carries its own numbers. An
// invalid declaration is one clang gave up on.
static const ASTRecordLayout *recordLayout(const RecordDecl *RD) {
  if (!RD || !RD->isCompleteDefinition() || RD->isInvalidDecl() ||
      RD->isDependentContext())
    return nullptr;
  return &RD->getASTContext().getASTRecordLayout(RD);
}

void JSONNodeDumper::VisitFieldDecl(const FieldDecl *FD) {
  VisitNamedDecl(FD);
  writeQualType("type", FD->getType());
  // Where the field lands, which the types of the fields before it do not
  // give: the padding between them is the target ABI's to decide, so a
  // consumer reading one buffer through more than one type cannot recover it
  // from the dump. In bits, so that a bit-field has an offset at all --
  // `unsigned lo : 3; unsigned hi : 5;` sit at 0 and 3 inside one byte -- and
  // a consumer that wants bytes divides by eight. The record's own size and
  // align are whole bytes in every case and are written as such.
  //
  // dyn_cast rather than FieldDecl::getParent, which insists the context is a
  // RecordDecl: an ObjCIvarDecl is a FieldDecl declared in an interface, and
  // reaches this function if its own visitor ever stops covering it.
  if (const auto *RD = dyn_cast<RecordDecl>(FD->getDeclContext()))
    if (const ASTRecordLayout *L = recordLayout(RD))
      OB.attribute("offsetBits",
                   static_cast<int64_t>(L->getFieldOffset(FD->getFieldIndex())));
  attributeOnlyIfTrue("mutable", FD->isMutable());
  attributeOnlyIfTrue("modulePrivate", FD->isModulePrivate());
  attributeOnlyIfTrue("isBitfield", FD->isBitField());
  attributeOnlyIfTrue("hasInClassInitializer", FD->hasInClassInitializer());
}

void JSONNodeDumper::VisitFunctionDecl(const FunctionDecl *FD) {
  VisitNamedDecl(FD);
  writeQualType("type", FD->getType());
  writeCanonicalFunctionType(FD);
  // The return type on its own. A parameter, a field and a variable each have
  // a `type` of their own to carry what the type resolves to; a return type
  // was written only inside the function type, where it is a substring a
  // consumer would have to find -- and the one place the structure could not
  // reach. ObjCMethodDecl has spelled it `returnType` all along.
  writeQualType("returnType", FD->getReturnType());
  writeQualifier(FD, ScopeSpelling::Name);

  // What this declaration spelled, as upstream emits it.
  if (StorageClass SC = FD->getStorageClass())
    OB.attribute("storageClass", VarDecl::getStorageClassSpecifierString(SC));

  // ... and, for a method, whether it is static, which the spelling above
  // does not answer. `static` is written on the in-class declaration and not
  // repeated on an out-of-line definition, so the definition -- the node
  // carrying the body, and the one a consumer resolving a call lands on --
  // has storageClass none. `operator new` and `operator delete` are static
  // with nothing written at all. CXXMethodDecl::isStatic consults the
  // canonical declaration and knows about both, so it is the field to read
  // when the question is "does this function have an object", and the
  // difference between a static member function and an instance one whose
  // body happens never to mention `this`.
  if (const auto *MD = dyn_cast<CXXMethodDecl>(FD))
    attributeOnlyIfTrue("isStatic", MD->isStatic());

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
    OB.attribute("explicitlyDefaulted",
                  FD->isDeleted() ? "deleted" : "default");

  // Template specialisation metadata. When this FunctionDecl is an
  // implicit/explicit instantiation of a function template, emit the
  // resolved template-argument list and the kind of specialisation, so
  // downstream consumers (faial) can link the concrete decl back to its
  // template and the argument values that produced it.
  if (const TemplateArgumentList *TAL =
          FD->getTemplateSpecializationArgs()) {
    writeTemplateArgs(TAL->asArray());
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
      OB.attribute("specializationKind", SK);
    if (const FunctionTemplateDecl *PT = FD->getPrimaryTemplate())
      writeBareDeclRefAsAttribute("primaryTemplate", PT);
  }
}

void JSONNodeDumper::VisitEnumDecl(const EnumDecl *ED) {
  VisitNamedDecl(ED);
  if (ED->isFixed())
    writeQualType("fixedUnderlyingType", ED->getIntegerType());
  if (ED->isScoped())
    OB.attribute("scopedEnumTag",
                  ED->isScopedUsingClassTag() ? "class" : "struct");
}
void JSONNodeDumper::VisitEnumConstantDecl(const EnumConstantDecl *ECD) {
  VisitNamedDecl(ECD);
  writeQualType("type", ECD->getType());
}

void JSONNodeDumper::VisitRecordDecl(const RecordDecl *RD) {
  VisitNamedDecl(RD);
  // VisitNamedDecl writes nothing for a record whose tag is anonymous. When a
  // typedef names it, write that name here: it is the one the dump already uses
  // for this record everywhere else, and without it the node carrying the
  // fields is the only place that does not name them.
  if (std::string Name = anonRecordName(RD, PrintPolicy); !Name.empty())
    OB.attribute("name", Name);
  // A record's identity is its name and its enclosing scopes, and the name
  // alone does not separate a::S from b::S, nor Outer::Inner from a top-level
  // Inner. Every *use* of the type is already spelled with its scopes, since
  // the printing policy does not suppress them; this is what puts the
  // declaration in the same vocabulary.
  writeQualifier(RD, ScopeSpelling::Type);
  attributeOnlyIfTrue("completeDefinition", RD->isCompleteDefinition());
  if (const ASTRecordLayout *L = recordLayout(RD)) {
    OB.attribute("size", static_cast<int64_t>(L->getSize().getQuantity()));
    OB.attribute("align",
                 static_cast<int64_t>(L->getAlignment().getQuantity()));
  }
}
void JSONNodeDumper::VisitCXXRecordDecl(const CXXRecordDecl *RD) {
  VisitRecordDecl(RD);

  // All other information requires a complete definition.
  if (!RD->isCompleteDefinition())
    return;

  writeCXXRecordDefinitionData("definitionData", RD);
  if (RD->getNumBases()) {
    OB.attributeArrayN("bases", RD->getNumBases(), [this, RD] {
      for (const auto &Spec : RD->bases())
        writeCXXBaseSpecifierValue(Spec);
    });
  }
}

void JSONNodeDumper::VisitClassTemplateSpecializationDecl(
    const ClassTemplateSpecializationDecl *SD) {
  // ConstDeclVisitor dispatches on the most derived kind, so the record
  // fields have to be written from here rather than being inherited.
  VisitCXXRecordDecl(SD);
  // What the specialisation was instantiated with. A FunctionDecl
  // specialisation has carried this since it was added; a record's arguments
  // were reachable only as the printed spelling in the `qualifier` of what it
  // contains, i.e. not at all for the specialisation itself.
  //
  // Also reached by ClassTemplatePartialSpecializationDecl, which is a
  // ClassTemplateSpecializationDecl and defines no visitor of its own. There
  // the arguments are the pattern the partial specialisation matches, and a
  // parameter inside it is canonical rather than named: `P<T *, T *>` reports
  // two `type-parameter-0-0 *`, which is what clang stores.
  writeTemplateArgs(SD->getTemplateArgs().asArray());
}

void JSONNodeDumper::VisitTemplateTypeParmDecl(const TemplateTypeParmDecl *D) {
  VisitNamedDecl(D);
  OB.attribute("depth", D->getDepth());
  OB.attribute("index", D->getIndex());
  attributeOnlyIfTrue("isParameterPack", D->isParameterPack());

  if (D->hasDefaultArgument())
    OB.attributeObject("defaultArg", [=] {
      writeTemplateArgument(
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
  writeQualType("type", D->getType());
  OB.attribute("depth", D->getDepth());
  OB.attribute("index", D->getIndex());
  attributeOnlyIfTrue("isParameterPack", D->isParameterPack());

  if (D->hasDefaultArgument())
    OB.attributeObject("defaultArg", [=] {
      writeTemplateArgument(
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
  OB.attribute("depth", D->getDepth());
  OB.attribute("index", D->getIndex());
  attributeOnlyIfTrue("isParameterPack", D->isParameterPack());

  if (D->hasDefaultArgument()) {
    const auto *From = D->getDefaultArgStorage().getInheritedFrom();
    OB.attributeObject("defaultArg", [=] {
      writeTemplateArgument(D->getDefaultArgument().getArgument(),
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
  OB.attribute("language", Lang);
  attributeOnlyIfTrue("hasBraces", LSD->hasBraces());
}

void JSONNodeDumper::VisitAccessSpecDecl(const AccessSpecDecl *ASD) {
  OB.attribute("access", createAccessSpecifier(ASD->getAccess()));
}

void JSONNodeDumper::VisitFriendDecl(const FriendDecl *FD) {
  if (const TypeSourceInfo *T = FD->getFriendType())
    writeQualType("type", T->getType());
}

void JSONNodeDumper::VisitObjCIvarDecl(const ObjCIvarDecl *D) {
  VisitNamedDecl(D);
  writeQualType("type", D->getType());
  attributeOnlyIfTrue("synthesized", D->getSynthesize());
  switch (D->getAccessControl()) {
  case ObjCIvarDecl::None: OB.attribute("access", "none"); break;
  case ObjCIvarDecl::Private: OB.attribute("access", "private"); break;
  case ObjCIvarDecl::Protected: OB.attribute("access", "protected"); break;
  case ObjCIvarDecl::Public: OB.attribute("access", "public"); break;
  case ObjCIvarDecl::Package: OB.attribute("access", "package"); break;
  }
}

void JSONNodeDumper::VisitObjCMethodDecl(const ObjCMethodDecl *D) {
  VisitNamedDecl(D);
  writeQualType("returnType", D->getReturnType());
  OB.attribute("instance", D->isInstanceMethod());
  attributeOnlyIfTrue("variadic", D->isVariadic());
}

void JSONNodeDumper::VisitObjCTypeParamDecl(const ObjCTypeParamDecl *D) {
  VisitNamedDecl(D);
  writeQualType("type", D->getUnderlyingType());
  attributeOnlyIfTrue("bounded", D->hasExplicitBound());
  switch (D->getVariance()) {
  case ObjCTypeParamVariance::Invariant:
    break;
  case ObjCTypeParamVariance::Covariant:
    OB.attribute("variance", "covariant");
    break;
  case ObjCTypeParamVariance::Contravariant:
    OB.attribute("variance", "contravariant");
    break;
  }
}

void JSONNodeDumper::VisitObjCCategoryDecl(const ObjCCategoryDecl *D) {
  VisitNamedDecl(D);
  writeBareDeclRefAsAttribute("interface", D->getClassInterface());
  writeBareDeclRefAsAttribute("implementation", D->getImplementation());

  if (D->protocol_size()) {
    OB.attributeArrayN("protocols", D->protocol_size(), [&] {
      for (const auto *P : D->protocols())
        writeBareDeclRefValue(P);
    });
  }
}

void JSONNodeDumper::VisitObjCCategoryImplDecl(const ObjCCategoryImplDecl *D) {
  VisitNamedDecl(D);
  writeBareDeclRefAsAttribute("interface", D->getClassInterface());
  writeBareDeclRefAsAttribute("categoryDecl", D->getCategoryDecl());
}

void JSONNodeDumper::VisitObjCProtocolDecl(const ObjCProtocolDecl *D) {
  VisitNamedDecl(D);

  if (D->protocol_size()) {
    OB.attributeArrayN("protocols", D->protocol_size(), [&] {
      for (const auto *P : D->protocols())
        writeBareDeclRefValue(P);
    });
  }
}

void JSONNodeDumper::VisitObjCInterfaceDecl(const ObjCInterfaceDecl *D) {
  VisitNamedDecl(D);
  writeBareDeclRefAsAttribute("super", D->getSuperClass());
  writeBareDeclRefAsAttribute("implementation", D->getImplementation());

  // ObjCInterfaceDecl doesn't expose protocol_size() directly (unlike
  // ObjCCategoryDecl/ObjCProtocolDecl). Stay indefinite-length here;
  // ObjC interfaces are essentially absent from CUDA output.
  if (D->protocols().begin() != D->protocols().end()) {
    OB.attributeArray("protocols", [&] {
      for (const auto *P : D->protocols())
        writeBareDeclRefValue(P);
    });
  }
}

void JSONNodeDumper::VisitObjCImplementationDecl(
    const ObjCImplementationDecl *D) {
  VisitNamedDecl(D);
  writeBareDeclRefAsAttribute("super", D->getSuperClass());
  writeBareDeclRefAsAttribute("interface", D->getClassInterface());
}

void JSONNodeDumper::VisitObjCCompatibleAliasDecl(
    const ObjCCompatibleAliasDecl *D) {
  VisitNamedDecl(D);
  writeBareDeclRefAsAttribute("interface", D->getClassInterface());
}

void JSONNodeDumper::VisitObjCPropertyDecl(const ObjCPropertyDecl *D) {
  VisitNamedDecl(D);
  writeQualType("type", D->getType());
  // We do not care about objective C code
}

void JSONNodeDumper::VisitObjCPropertyImplDecl(const ObjCPropertyImplDecl *D) {
  VisitNamedDecl(D->getPropertyDecl());
  OB.attribute("implKind", D->getPropertyImplementation() ==
                                    ObjCPropertyImplDecl::Synthesize
                                ? "synthesize"
                                : "dynamic");
  writeBareDeclRefAsAttribute("propertyDecl", D->getPropertyDecl());
  writeBareDeclRefAsAttribute("ivarDecl", D->getPropertyIvarDecl());
}

void JSONNodeDumper::VisitBlockDecl(const BlockDecl *D) {
  attributeOnlyIfTrue("variadic", D->isVariadic());
  attributeOnlyIfTrue("capturesThis", D->capturesCXXThis());
}

void JSONNodeDumper::VisitObjCEncodeExpr(const ObjCEncodeExpr *OEE) {
  writeQualType("encodedType", OEE->getEncodedType());
}

void JSONNodeDumper::VisitObjCMessageExpr(const ObjCMessageExpr *OME) {
  std::string Str;
  llvm::raw_string_ostream OS(Str);

  OME->getSelector().print(OS);
  OB.attribute("selector", OS.str());
  // We do not care about objective C
}

void JSONNodeDumper::VisitObjCBoxedExpr(const ObjCBoxedExpr *OBE) {
  if (const ObjCMethodDecl *MD = OBE->getBoxingMethod()) {
    std::string Str;
    llvm::raw_string_ostream OS(Str);

    MD->getSelector().print(OS);
    OB.attribute("selector", OS.str());
  }
}

void JSONNodeDumper::VisitObjCSelectorExpr(const ObjCSelectorExpr *OSE) {
  std::string Str;
  llvm::raw_string_ostream OS(Str);

  OSE->getSelector().print(OS);
  OB.attribute("selector", OS.str());
}

void JSONNodeDumper::VisitObjCProtocolExpr(const ObjCProtocolExpr *OPE) {
  writeBareDeclRefAsAttribute("protocol", OPE->getProtocol());
}

void JSONNodeDumper::VisitObjCPropertyRefExpr(const ObjCPropertyRefExpr *OPRE) {
  if (OPRE->isImplicitProperty()) {
    OB.attribute("propertyKind", "implicit");
    if (const ObjCMethodDecl *MD = OPRE->getImplicitPropertyGetter())
      writeBareDeclRefAsAttribute("getter", MD);
    if (const ObjCMethodDecl *MD = OPRE->getImplicitPropertySetter())
      writeBareDeclRefAsAttribute("setter", MD);
  } else {
    OB.attribute("propertyKind", "explicit");
    writeBareDeclRefAsAttribute("property", OPRE->getExplicitProperty());
  }

  attributeOnlyIfTrue("isSuperReceiver", OPRE->isSuperReceiver());
  attributeOnlyIfTrue("isMessagingGetter", OPRE->isMessagingGetter());
  attributeOnlyIfTrue("isMessagingSetter", OPRE->isMessagingSetter());
}

void JSONNodeDumper::VisitObjCSubscriptRefExpr(
    const ObjCSubscriptRefExpr *OSRE) {
  OB.attribute("subscriptKind",
                OSRE->isArraySubscriptRefExpr() ? "array" : "dictionary");

  if (const ObjCMethodDecl *MD = OSRE->getAtIndexMethodDecl())
    writeBareDeclRefAsAttribute("getter", MD);
  if (const ObjCMethodDecl *MD = OSRE->setAtIndexMethodDecl())
    writeBareDeclRefAsAttribute("setter", MD);
}

void JSONNodeDumper::VisitObjCIvarRefExpr(const ObjCIvarRefExpr *OIRE) {
  writeBareDeclRefAsAttribute("decl", OIRE->getDecl());
  attributeOnlyIfTrue("isFreeIvar", OIRE->isFreeIvar());
}

void JSONNodeDumper::VisitObjCBoolLiteralExpr(const ObjCBoolLiteralExpr *OBLE) {
  OB.attribute("value", OBLE->getValue() ? "__objc_yes" : "__objc_no");
}

void JSONNodeDumper::VisitDeclRefExpr(const DeclRefExpr *DRE) {
  writeBareDeclRefAsAttribute("referencedDecl", DRE->getDecl());
  if (DRE->getDecl() != DRE->getFoundDecl())
    writeBareDeclRefAsAttribute("foundReferencedDecl",
                                DRE->getFoundDecl());
}

void JSONNodeDumper::VisitPredefinedExpr(const PredefinedExpr *PE) {
  OB.attribute("name", PredefinedExpr::getIdentKindName(PE->getIdentKind()));
}

void JSONNodeDumper::VisitUnaryOperator(const UnaryOperator *UO) {
  OB.attribute("opcode", UnaryOperator::getOpcodeStr(UO->getOpcode()));
  // `++` and `--` print the same opcode either way round, and `a[i++]` and
  // `a[++i]` touch different elements. Written on every increment and
  // decrement, false included, so an absent field means an older dump rather
  // than a prefix operator.
  if (UO->isIncrementDecrementOp())
    OB.attribute("isPostfix", UO->isPostfix());
}

void JSONNodeDumper::VisitBinaryOperator(const BinaryOperator *BO) {
  // Pilot port: emits via the abstract OutputBackend (OB) inherited from
  // OutputStreamer rather than the JSON-specific JOS. Behavior is identical
  // for the JSON backend because JsonBackend forwards every method to the
  // same json::OStream that JOS references.
  OB.attribute("opcode", BinaryOperator::getOpcodeStr(BO->getOpcode()));
}

void JSONNodeDumper::VisitCompoundAssignOperator(
    const CompoundAssignOperator *CAO) {
  VisitBinaryOperator(CAO);
  writeQualType("computeLHSType", CAO->getComputationLHSType());
  writeQualType("computeResultType", CAO->getComputationResultType());
}

void JSONNodeDumper::VisitMemberExpr(const MemberExpr *ME) {
  ValueDecl *VD = ME->getMemberDecl();
  OB.attribute("name", VD && VD->getDeclName() ? VD->getNameAsString() : "");
  // The method a member call resolved to, in the shape a DeclRefExpr uses for
  // the same job -- which is how an operator call already arrives, so
  // `r.get(0)` and `r[1]` stop being two different problems.
  //
  // Written only for a member function, and not for a field: `name` and the
  // receiver's type name a field between them, while they leave a member
  // function under an overload set that overload resolution alone settles.
  // Two declarations differing only in a trailing const are the ordinary
  // case -- one per accessor, in any class offering a const and a non-const
  // one -- and neither the call site nor the receiver's type carries the
  // const, so nothing in the node reached the declaration. Both are here in
  // the dump, told apart by their canonicalType (`float (long)` against
  // `float (long) const`), which is what the reference carries.
  if (isa_and_nonnull<FunctionDecl>(VD))
    writeBareDeclRefAsAttribute("referencedDecl", VD);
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
  case CXX_NEW_INITIALIZATION_STYLE_PARENS: OB.attribute("initStyle", "call"); break;
  case CXX_NEW_INITIALIZATION_STYLE_BRACES: OB.attribute("initStyle", "list"); break;
  }
  if (const FunctionDecl *FD = NE->getOperatorNew())
    writeBareDeclRefAsAttribute("operatorNewDecl", FD);
  if (const FunctionDecl *FD = NE->getOperatorDelete())
    writeBareDeclRefAsAttribute("operatorDeleteDecl", FD);
}
void JSONNodeDumper::VisitCXXDeleteExpr(const CXXDeleteExpr *DE) {
  attributeOnlyIfTrue("isGlobal", DE->isGlobalDelete());
  attributeOnlyIfTrue("isArray", DE->isArrayForm());
  attributeOnlyIfTrue("isArrayAsWritten", DE->isArrayFormAsWritten());
  if (const FunctionDecl *FD = DE->getOperatorDelete())
    writeBareDeclRefAsAttribute("operatorDeleteDecl", FD);
}

void JSONNodeDumper::VisitCXXThisExpr(const CXXThisExpr *TE) {
  attributeOnlyIfTrue("implicit", TE->isImplicit());
}

void JSONNodeDumper::VisitCastExpr(const CastExpr *CE) {
  // Clang's own classification of the conversion, spelled exactly as
  // upstream's JSON AST dumper spells it ("IntegralCast", "LValueToRValue",
  // "BitCast", ...). Consumers would otherwise have to re-derive it by
  // comparing this node's type against the operand's, which cannot separate
  // reinterpretations from value conversions (BitCast vs IntegralCast can
  // present with the same type pair).
  //
  // ConstStmtVisitor dispatches every CastExpr subclass without its own
  // Visit method here, so this one line covers CStyleCastExpr and the
  // CXX*CastExpr family as well as ImplicitCastExpr.
  OB.attribute("castKind", CE->getCastKindName());
  if (!CE->path_empty()) {
    OB.attributeArrayN("path", CE->path_size(), [&] {
      for (auto I = CE->path_begin(), E = CE->path_end(); I != E; ++I) {
        const CXXBaseSpecifier *Base = *I;
        const auto *RD = cast<CXXRecordDecl>(
            Base->getType()->getAs<RecordType>()->getDecl());
        OB.object([&] {
          OB.attribute("name", RD->getName());
          attributeOnlyIfTrue("isVirtual", Base->isVirtual());
        });
      }
    });
  }
  // FIXME: This may not be useful information as it can be obtusely gleaned
  // from the inner[] array.
  if (const NamedDecl *ND = CE->getConversionFunction())
    writeBareDeclRefAsAttribute("conversionFunc", ND);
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
  case UETT_DataSizeOf: OB.attribute("name", "data_sizeof"); break;
  case UETT_VectorElements: OB.attribute("name", "vec_elements"); break;
#endif
#if LLVM_VERSION_MAJOR >= 19
  case UETT_PtrAuthTypeDiscriminator:
    OB.attribute("name", "__builtin_ptrauth_type_discriminator"); break;
#endif
#if LLVM_VERSION_MAJOR >= 21
  case UETT_CountOf: OB.attribute("name", "_Countof"); break;
#endif
  case UETT_SizeOf: OB.attribute("name", "sizeof"); break;
  case UETT_AlignOf: OB.attribute("name", "alignof"); break;
  case UETT_VecStep:  OB.attribute("name", "vec_step"); break;
  case UETT_PreferredAlignOf:  OB.attribute("name", "__alignof"); break;
  case UETT_OpenMPRequiredSimdAlign:
    OB.attribute("name", "__builtin_omp_required_simd_align"); break;
  }
  if (TTE->isArgumentType())
    writeQualType("argType", TTE->getArgumentType());
}

void JSONNodeDumper::VisitSizeOfPackExpr(const SizeOfPackExpr *SOPE) {
  VisitNamedDecl(SOPE->getPack());
}

void JSONNodeDumper::VisitUnresolvedLookupExpr(
    const UnresolvedLookupExpr *ULE) {
  OB.attribute("name", ULE->getName().getAsString());

  OB.attributeArrayN("lookups", ULE->getNumDecls(), [this, ULE] {
    for (const NamedDecl *D : ULE->decls())
      writeBareDeclRefValue(D);
  });
}

void JSONNodeDumper::VisitAddrLabelExpr(const AddrLabelExpr *ALE) {
  OB.attribute("name", ALE->getLabel()->getName());
  OB.attribute("labelDeclId", createPointerRepresentation(ALE->getLabel()));
}

void JSONNodeDumper::VisitCXXTypeidExpr(const CXXTypeidExpr *CTE) {
  if (CTE->isTypeOperand()) {
    QualType Unadjusted = CTE->getTypeOperandSourceInfo()->getType();
    writeQualType("typeArg", Unadjusted);
  }
}

void JSONNodeDumper::VisitConstantExpr(const ConstantExpr *CE) {
  if (CE->getResultAPValueKind() != APValue::None) {
    std::string Str;
    llvm::raw_string_ostream OS(Str);
    CE->getAPValueResult().printPretty(OS, *Context, CE->getType());
    OB.attribute("value", OS.str());
  }
}

void JSONNodeDumper::VisitInitListExpr(const InitListExpr *ILE) {
  if (const FieldDecl *FD = ILE->getInitializedFieldInUnion())
    writeBareDeclRefAsAttribute("field", FD);
}

void JSONNodeDumper::VisitGenericSelectionExpr(
    const GenericSelectionExpr *GSE) {
  attributeOnlyIfTrue("resultDependent", GSE->isResultDependent());
}

void JSONNodeDumper::VisitCXXUnresolvedConstructExpr(
    const CXXUnresolvedConstructExpr *UCE) {
  if (UCE->getType() != UCE->getTypeAsWritten())
    writeQualType("typeAsWritten", UCE->getTypeAsWritten());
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
  writeQualType("ctorType", Ctor->getType());
  attributeOnlyIfTrue("elidable", CE->isElidable());
  attributeOnlyIfTrue("list", CE->isListInitialization());
  attributeOnlyIfTrue("initializer_list", CE->isStdInitListInitialization());
  attributeOnlyIfTrue("zeroing", CE->requiresZeroInitialization());
  attributeOnlyIfTrue("hadMultipleCandidates", CE->hadMultipleCandidates());

  switch (CE->getConstructionKind()) {
  case CXX_CONSTRUCTION_KIND_COMPLETE:
    OB.attribute("constructionKind", "complete");
    break;
  case CXX_CONSTRUCTION_KIND_DELEGATING:
    OB.attribute("constructionKind", "delegating");
    break;
  case CXX_CONSTRUCTION_KIND_NON_VIRTUAL:
    OB.attribute("constructionKind", "non-virtual base");
    break;
  case CXX_CONSTRUCTION_KIND_VIRTUAL:
    OB.attribute("constructionKind", "virtual base");
    break;
  }
}

void JSONNodeDumper::VisitExprWithCleanups(const ExprWithCleanups *EWC) {
    attributeOnlyIfTrue("cleanupsHaveSideEffects",
                        EWC->cleanupsHaveSideEffects());
    if (EWC->getNumObjects()) {
        OB.attributeArrayN("cleanups", EWC->getNumObjects(), [this, EWC] {
        for (const ExprWithCleanups::CleanupObject &CO : EWC->getObjects())
            if (auto *BD = CO.dyn_cast<BlockDecl *>()) {
              writeBareDeclRefValue(BD);
            } else if (auto *CLE = CO.dyn_cast<CompoundLiteralExpr *>()) {
              OB.object([&] {
                OB.attribute("id", createPointerRepresentation(CLE));
                OB.attribute("kind", CLE->getStmtClassName());
              });
            } else {
            llvm_unreachable("unexpected cleanup object type");
            }
        });
    }
}

void JSONNodeDumper::VisitCXXBindTemporaryExpr(
    const CXXBindTemporaryExpr *BTE) {
  const CXXTemporary *Temp = BTE->getTemporary();
  OB.attribute("temp", createPointerRepresentation(Temp));
  if (const CXXDestructorDecl *Dtor = Temp->getDestructor())
    writeBareDeclRefAsAttribute("dtor", Dtor);
}

void JSONNodeDumper::VisitMaterializeTemporaryExpr(
    const MaterializeTemporaryExpr *MTE) {
  if (const ValueDecl *VD = MTE->getExtendingDecl())
    writeBareDeclRefAsAttribute("extendingDecl", VD);

  switch (MTE->getStorageDuration()) {
  case SD_Automatic:
    OB.attribute("storageDuration", "automatic");
    break;
  case SD_Dynamic:
    OB.attribute("storageDuration", "dynamic");
    break;
  case SD_FullExpression:
    OB.attribute("storageDuration", "full expression");
    break;
  case SD_Static:
    OB.attribute("storageDuration", "static");
    break;
  case SD_Thread:
    OB.attribute("storageDuration", "thread");
    break;
  }

  attributeOnlyIfTrue("boundToLValueRef", MTE->isBoundToLvalueReference());
}

void JSONNodeDumper::VisitCXXDependentScopeMemberExpr(
    const CXXDependentScopeMemberExpr *DSME) {
  OB.attribute("member", DSME->getMember().getAsString());
  attributeOnlyIfTrue("hasTemplateKeyword", DSME->hasTemplateKeyword());
  attributeOnlyIfTrue("hasExplicitTemplateArgs",
                      DSME->hasExplicitTemplateArgs());

  if (DSME->getNumTemplateArgs()) {
    OB.attributeArrayN("explicitTemplateArgs", DSME->getNumTemplateArgs(),
                       [DSME, this] {
      for (const TemplateArgumentLoc &TAL : DSME->template_arguments())
        OB.object(
            [&TAL, this] {
              writeTemplateArgument(TAL.getArgument(), TAL.getSourceRange());
            });
    });
  }
}

void JSONNodeDumper::VisitDependentScopeDeclRefExpr(
    const DependentScopeDeclRefExpr *DSDRE) {
  OB.attribute("name", DSDRE->getDeclName().getAsString());

#if LLVM_VERSION_MAJOR >= 22
  if (NestedNameSpecifier NNS = DSDRE->getQualifier()) {
    std::string Q;
    llvm::raw_string_ostream SOS(Q);
    NNS.print(SOS, PrintPolicy);
    OB.attribute("nestedNameSpecifier", Q);
  }
#else
  if (const NestedNameSpecifier *NNS = DSDRE->getQualifier()) {
    std::string Q;
    llvm::raw_string_ostream SOS(Q);
    NNS->print(SOS, PrintPolicy);
    OB.attribute("nestedNameSpecifier", Q);
  }
#endif

  attributeOnlyIfTrue("hasTemplateKeyword", DSDRE->hasTemplateKeyword());
  attributeOnlyIfTrue("hasExplicitTemplateArgs",
                      DSDRE->hasExplicitTemplateArgs());

  if (DSDRE->getNumTemplateArgs()) {
    OB.attributeArrayN("explicitTemplateArgs", DSDRE->getNumTemplateArgs(),
                       [DSDRE, this] {
      for (const TemplateArgumentLoc &TAL : DSDRE->template_arguments())
        OB.object(
            [&TAL, this] {
              writeTemplateArgument(TAL.getArgument(), TAL.getSourceRange());
            });
    });
  }
}

void JSONNodeDumper::VisitIntegerLiteral(const IntegerLiteral *IL) {
   llvm::SmallString<16> Buffer;
   IL->getValue().toString(Buffer,
                           /*Radix=*/10, IL->getType()->isSignedIntegerType());
   OB.attribute("value", Buffer);
}
void JSONNodeDumper::VisitCharacterLiteral(const CharacterLiteral *CL) {
  // FIXME: This should probably print the character literal as a string,
  // rather than as a numerical value. It would be nice if the behavior matched
  // what we do to print a string literal; right now, it is impossible to tell
  // the difference between 'a' and L'a' in C from the JSON output.
  OB.attribute("value", CL->getValue());
}
void JSONNodeDumper::VisitFixedPointLiteral(const FixedPointLiteral *FPL) {
  OB.attribute("value", FPL->getValueAsString(/*Radix=*/10));
}
void JSONNodeDumper::VisitFloatingLiteral(const FloatingLiteral *FL) {
  OB.attribute("value", FL->getValueAsApproximateDouble());
}
void JSONNodeDumper::VisitStringLiteral(const StringLiteral *SL) {
  std::string Buffer;
  llvm::raw_string_ostream SS(Buffer);
  SL->outputString(SS);
  OB.attribute("value", SS.str());
}
void JSONNodeDumper::VisitCXXBoolLiteralExpr(const CXXBoolLiteralExpr *BLE) {
  OB.attribute("value", BLE->getValue());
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
  OB.attribute("name", LS->getName());
  OB.attribute("declId", createPointerRepresentation(LS->getDecl()));
}
void JSONNodeDumper::VisitGotoStmt(const GotoStmt *GS) {
  OB.attribute("targetLabelDeclId",
                createPointerRepresentation(GS->getLabel()));
}

void JSONNodeDumper::VisitWhileStmt(const WhileStmt *WS) {
  attributeOnlyIfTrue("hasVar", WS->hasVarStorage());
}

void JSONNodeDumper::VisitGCCAsmStmt(const GCCAsmStmt *AS) {
  attributeOnlyIfTrue("isVolatile", AS->isVolatile());
  attributeOnlyIfTrue("isSimple", AS->isSimple());

#if LLVM_VERSION_MAJOR >= 21
  OB.attribute("asmString", AS->getAsmString());
#else
  if (const StringLiteral *S = AS->getAsmString())
    OB.attribute("asmString", S->getString());
#endif

  OB.attribute("numOutputs", AS->getNumOutputs());
  OB.attribute("numInputs", AS->getNumInputs());

  // Per-operand constraints (outputs first, then inputs), in the same order
  // that operand expressions appear in `inner`.
  OB.attributeArrayN("constraints",
                     AS->getNumOutputs() + AS->getNumInputs(),
                     [AS, this] {
    for (unsigned i = 0, n = AS->getNumOutputs(); i != n; ++i)
      OB.value(AS->getOutputConstraint(i));
    for (unsigned i = 0, n = AS->getNumInputs(); i != n; ++i)
      OB.value(AS->getInputConstraint(i));
  });

  if (AS->getNumClobbers() > 0) {
    OB.attributeArrayN("clobbers", AS->getNumClobbers(), [AS, this] {
      for (unsigned i = 0, n = AS->getNumClobbers(); i != n; ++i)
        OB.value(AS->getClobber(i));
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
  OB.attribute("isNull", true);
}
void JSONNodeDumper::VisitTypeTemplateArgument(const TemplateArgument &TA) {
  writeQualType("type", TA.getAsType());
}
void JSONNodeDumper::VisitDeclarationTemplateArgument(
    const TemplateArgument &TA) {
  writeBareDeclRefAsAttribute("decl", TA.getAsDecl());
}
void JSONNodeDumper::VisitNullPtrTemplateArgument(const TemplateArgument &TA) {
  OB.attribute("isNullptr", true);
}
void JSONNodeDumper::VisitIntegralTemplateArgument(const TemplateArgument &TA) {
  OB.attribute("value", TA.getAsIntegral().getSExtValue());
}
void JSONNodeDumper::VisitTemplateTemplateArgument(const TemplateArgument &TA) {
  std::string Name;
  llvm::raw_string_ostream SOS(Name);
  TA.getAsTemplate().print(SOS, PrintPolicy);
  OB.attribute("name", Name);
}
void JSONNodeDumper::VisitTemplateExpansionTemplateArgument(
    const TemplateArgument &TA) {
  std::string Name;
  llvm::raw_string_ostream SOS(Name);
  TA.getAsTemplateOrTemplatePattern().print(SOS, PrintPolicy);
  OB.attribute("name", Name);
  OB.attribute("isExpansion", true);
}
void JSONNodeDumper::VisitExpressionTemplateArgument(
    const TemplateArgument &TA) {
  OB.attribute("isExpr", true);
  // Only where the traverser is not going to write the expression itself
  // -- see WriteArgumentContents.
  if (!WriteArgumentContents)
    return;
  if (const Expr *E = TA.getAsExpr())
    OB.attributeObject("inner", [E, this] { Visit(E); });
}
void JSONNodeDumper::VisitPackTemplateArgument(const TemplateArgument &TA) {
  OB.attribute("isPack", true);
  if (!WriteArgumentContents)
    return;
  OB.attributeArrayN("inner", TA.pack_size(), [&TA, this] {
    for (const TemplateArgument &Elt : TA.pack_elements())
      OB.object([&Elt, this] { Visit(Elt); });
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
  OB.attribute("name", C->getTagName());
  attributeOnlyIfTrue("selfClosing", C->isSelfClosing());
  attributeOnlyIfTrue("malformed", C->isMalformed());

  if (C->getNumAttrs()) {
    OB.attributeArrayN("attrs", C->getNumAttrs(), [&] {
      for (unsigned I = 0, E = C->getNumAttrs(); I < E; ++I) {
        OB.object([&] {
          OB.attribute("name", C->getAttr(I).Name);
          OB.attribute("value", C->getAttr(I).Value);
        });
      }
    });
  }
}

void JSONNodeDumper::visitHTMLEndTagComment(
    const comments::HTMLEndTagComment *C, const comments::FullComment *) {
  OB.attribute("name", C->getTagName());
}

void JSONNodeDumper::visitBlockCommandComment(
    const comments::BlockCommandComment *C, const comments::FullComment *) {
  OB.attribute("name", getCommentCommandName(C->getCommandID()));

  if (C->getNumArgs()) {
    OB.attributeArrayN("args", C->getNumArgs(), [&] {
      for (unsigned I = 0, E = C->getNumArgs(); I < E; ++I)
        OB.value(C->getArgText(I));
    });
  }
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
    OB.attribute("direction", "in");
    break;
  case PARAM_COMMAND_PASS_DIRECTION::Out:
    OB.attribute("direction", "out");
    break;
  case PARAM_COMMAND_PASS_DIRECTION::InOut:
    OB.attribute("direction", "in,out");
    break;
  }
  attributeOnlyIfTrue("explicit", C->isDirectionExplicit());

  if (C->hasParamName())
    OB.attribute("param", C->isParamIndexValid() ? C->getParamName(FC)
                                                  : C->getParamNameAsWritten());

  if (C->isParamIndexValid() && !C->isVarArgParam())
    OB.attribute("paramIdx", C->getParamIndex());
}

void JSONNodeDumper::visitTParamCommandComment(
    const comments::TParamCommandComment *C, const comments::FullComment *FC) {
  if (C->hasParamName())
    OB.attribute("param", C->isPositionValid() ? C->getParamName(FC)
                                                : C->getParamNameAsWritten());
  if (C->isPositionValid()) {
    if (C->getDepth()) {
      OB.attributeArrayN("positions", C->getDepth(), [&] {
        for (unsigned I = 0, E = C->getDepth(); I < E; ++I)
          OB.value(C->getIndex(I));
      });
    }
  }
}

void JSONNodeDumper::visitVerbatimBlockComment(
    const comments::VerbatimBlockComment *C, const comments::FullComment *) {
  OB.attribute("name", getCommentCommandName(C->getCommandID()));
  OB.attribute("closeName", C->getCloseName());
}

void JSONNodeDumper::visitVerbatimBlockLineComment(
    const comments::VerbatimBlockLineComment *C,
    const comments::FullComment *) {
  OB.attribute("text", C->getText());
}

void JSONNodeDumper::visitVerbatimLineComment(
    const comments::VerbatimLineComment *C, const comments::FullComment *) {
  OB.attribute("text", C->getText());
}

//===----------------------------------------------------------------------===//
// JSONDumper: whole-program emission, and the TU-tail launch-param hook.
//
// One invocation may be given several sources. They are dumped as a single
// TranslationUnitDecl node whose inner[] is every unit's top-level decls
// concatenated in input order, which is what lets a call in one file reach a
// definition in another. No merging: a declaration that reaches two units
// through a shared header is emitted twice.
//
// After a unit's decls, when the option is on, one {"kind": "LaunchParam",
// ...} entry per CUDA launch site (and per warning) is appended to the same
// array. Expression slots (grid/block/shared_mem/stream/args) carry resolved
// AST subtrees, with synthesis where the source has no real node
// (default-ctor + field stores, escape, default-1 axes).
//===----------------------------------------------------------------------===//

void JSONDumper::dumpProgram(OutputBackend &OB, ArrayRef<ASTContext *> Units,
                             const SerializationOptions &Opts) {
  assert(!Units.empty() && "dumpProgram needs at least one translation unit");

  // A dumper per unit rather than one dumper retargeted between units. The
  // per-unit state (SourceManager, printing policy, comment traits, the
  // loc-dedup cursor) belongs to exactly one context, and a child's output is
  // *deferred*: the lambda queued for a unit's last decl only runs once the
  // next unit's first decl is added. Retargeting a single dumper would
  // therefore print that last decl -- its SourceLocations belonging to one
  // context -- through the next unit's SourceManager. Separate dumpers each
  // keep their own; they share one stream, so the children still land in the
  // same inner[] array.
  std::vector<std::unique_ptr<JSONDumper>> Dumpers;
  Dumpers.reserve(Units.size());
  for (ASTContext *Ctx : Units)
    Dumpers.push_back(std::make_unique<JSONDumper>(
        OB, *Ctx, Opts, Dumpers.empty() ? nullptr : Dumpers.front().get()));

  Dumpers.front()->writeProgram(Dumpers);
}

void JSONDumper::writeProgram(ArrayRef<std::unique_ptr<JSONDumper>> Units) {
  const TranslationUnitDecl *TU = TUContext->getTranslationUnitDecl();
  // Runs synchronously: this is the stream's first AddChild, so it takes the
  // top-level path, which invokes the body rather than queueing it. Capturing
  // by reference is safe only for that reason.
  NodeDumper.AddChild([&] {
    NodeDumper.Visit(TU);
    ConstDeclVisitor<JSONDumper>::Visit(TU);
    for (const auto &U : Units) {
      ASTContext &Ctx = *U->TUContext;
      const TranslationUnitDecl *UnitTU = Ctx.getTranslationUnitDecl();
      for (const auto *A : UnitTU->attrs())
        U->BaseTraverser::Visit(A);
      if (const comments::FullComment *Comment =
              Ctx.getLocalCommentForDeclUncached(UnitTU))
        U->BaseTraverser::Visit(Comment, Comment);
      U->dumpDeclContext(cast<DeclContext>(UnitTU));
      if (NodeDumper.Opts.LaunchParams)
        U->emitLaunchParams(Ctx);
    }
  });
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
  auto &OB = NodeDumper.OB;
  OB.attribute("kind", "LaunchParam");
  OB.attributeObject("loc", [&] { NodeDumper.writeSourceLocation(R.Loc); });
  OB.attributeObject("range",
                      [&] { NodeDumper.writeSourceRange(SourceRange(R.Loc)); });
  if (R.LaunchForm == cuda_launch::LaunchRecord::Form::RuntimeAPI)
    OB.attribute("launch_api", R.LaunchAPI);
  if (R.Kernel)
    NodeDumper.writeBareDeclRefAsAttribute("kernel", R.Kernel);
  if (R.HostFunction)
    NodeDumper.writeBareDeclRefAsAttribute("host_function", R.HostFunction);

  if (R.Kernel) {
    if (const TemplateArgumentList *TAL =
            R.Kernel->getTemplateSpecializationArgs())
      NodeDumper.writeTemplateArgs(TAL->asArray(), "template_args");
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
    OB.attribute("notes",
                  "cudaLaunchKernel: kernel-arg aggregate not inspected");
    OB.attributeArrayN("args", 0, [] {});
  } else {
    for (const Expr *A : R.Args)
      NodeDumper.AddChild("args",
                          [this, A, &Ctx] { emitResolvedExprBody(A, Ctx); });
  }
}

void JSONDumper::emitLaunchWarning(const cuda_launch::LaunchWarning &W) {
  auto &OB = NodeDumper.OB;
  OB.attribute("kind", "LaunchParamWarning");
  OB.attributeObject("loc", [&] { NodeDumper.writeSourceLocation(W.Loc); });
  OB.attributeObject("range",
                      [&] { NodeDumper.writeSourceRange(SourceRange(W.Loc)); });
  OB.attribute("reason", "unresolved_kernel_callee");
  if (!W.API.empty())
    OB.attribute("launch_api", W.API);
  if (W.HostFunction)
    NodeDumper.writeBareDeclRefAsAttribute("host_function", W.HostFunction);
}

void JSONDumper::emitDim3Slot(StringRef Label, const cuda_launch::Dim3Axes &A,
                              ASTContext &Ctx) {
  NodeDumper.AddSingleChild(Label, [this, &A, &Ctx] {
    if (!A.Resolved) {
      // Scalar-fallback: x = original expr (or default 1 if absent),
      // y = z = 1.
      auto &OB = NodeDumper.OB;
      OB.attribute("kind", "CXXConstructExpr");
      OB.attribute("type", "dim3");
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

  // (4) `obj.field` where obj is a VarDecl with a CXXConstructExpr
  // initialiser whose constructor has a member-init-list entry for the
  // field: substitute with that member init, mapping ctor parameters to
  // the actual ctor call arguments. Closes the
  // `Range<N> I(ifirst+2, ilast-1); ... I.start` pattern by resolving
  // `I.start` to `ifirst+2` and `I.tpb` to the literal `16`. Opt-in via
  // SerializationOptions::InlineCtorFields — see the option's comment.
  if (NodeDumper.Opts.InlineCtorFields)
  if (const auto *ME = dyn_cast<MemberExpr>(E->IgnoreParenImpCasts())) {
    const CXXConstructorDecl *Ctor = nullptr;
    const CXXConstructExpr *CCE = nullptr;
    const Expr *FieldInit = nullptr;
    if (tryResolveMemberAccessTargets(ME, Ctor, CCE, FieldInit)) {
      bool Recursive = false;
      for (const FunctionDecl *Already : InliningStack) {
        if (Already->getCanonicalDecl() == Ctor->getCanonicalDecl()) {
          Recursive = true;
          break;
        }
      }
      if (!Recursive) {
        llvm::DenseMap<const VarDecl *, const Expr *> Subst;
        unsigned N = std::min(CCE->getNumArgs(), Ctor->getNumParams());
        for (unsigned I = 0; I < N; ++I)
          Subst[Ctor->getParamDecl(I)] = CCE->getArg(I);
        InliningStack.push_back(Ctor);
        emitSubstitutedExprBody(FieldInit, Subst, Ctx);
        InliningStack.pop_back();
        return;
      }
    }
  }

  // (5) Fallback: emit the AST subtree as-is.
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

bool JSONDumper::tryResolveMemberAccessTargets(
    const MemberExpr *ME,
    const CXXConstructorDecl *&OutCtor,
    const CXXConstructExpr *&OutCCE,
    const Expr *&OutFieldInit) const {
  if (!ME)
    return false;
  const Expr *Base = ME->getBase();
  if (!Base)
    return false;
  Base = Base->IgnoreParenImpCasts();
  // The base may be a CXXThisExpr-wrapped arrow access (`p->f`); skip
  // those — we only handle plain dot access on a named VarDecl.
  const auto *DRE = dyn_cast<DeclRefExpr>(Base);
  if (!DRE)
    return false;
  const auto *VD = dyn_cast<VarDecl>(DRE->getDecl());
  if (!VD || !VD->hasInit())
    return false;
  const Expr *Init = VD->getInit();
  // Peel the usual wrappers before looking for CXXConstructExpr.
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
    if (const auto *CCE = dyn_cast<CXXConstructExpr>(Init)) {
      const CXXConstructorDecl *Ctor = CCE->getConstructor();
      if (!Ctor)
        return false;
      // An elidable copy/move ctor wraps the real construction —
      // unwrap once and keep looking.
      if ((Ctor->isCopyConstructor() || Ctor->isMoveConstructor()) &&
          CCE->getNumArgs() == 1) {
        Init = CCE->getArg(0);
        continue;
      }
      const ValueDecl *MemberDecl = ME->getMemberDecl();
      const auto *FD = dyn_cast_or_null<FieldDecl>(MemberDecl);
      if (!FD)
        return false;
      for (const CXXCtorInitializer *CI : Ctor->inits()) {
        if (!CI->isMemberInitializer())
          continue;
        if (CI->getMember() != FD)
          continue;
        const Expr *FieldInit = CI->getInit();
        if (!FieldInit)
          return false;
        OutCtor = Ctor;
        OutCCE = CCE;
        OutFieldInit = FieldInit;
        return true;
      }
      return false;
    }
    return false;
  }
  return false;
}

void JSONDumper::emitSubstitutedExprBody(
    const Expr *E,
    llvm::DenseMap<const VarDecl *, const Expr *> Subst,
    ASTContext &Ctx) {
  if (!E) {
    emitSyntheticIntegerLiteralBody(0);
    return;
  }

  // A SubstNonTypeTemplateParmExpr is a transparent wrapper around a concrete
  // value; the generic fall-through below would emit it with inner=[value]
  // (1 item) instead of the required inner=[NonTypeTemplateParmDecl; value]
  // (2 items). Inline its replacement — the same "resolve to the value"
  // policy as the integer const-fold below, generalised to non-integer
  // (e.g. bool) NTTPs. Mirrors the guard in emitStmtAsIsInline.
  if (const auto *S = dyn_cast<SubstNonTypeTemplateParmExpr>(E)) {
    emitSubstitutedExprBody(S->getReplacement(), Subst, Ctx);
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

  // Const-fold any subtree that evaluates to an integer constant. Lets
  // a ctor member-init like `tpb(N)`, where N is a non-type template
  // parameter substituted with the literal 16, flatten to an
  // IntegerLiteral — and avoids descending into nodes (like
  // SubstNonTypeTemplateParmExpr) whose JSON shape needs the
  // ASTNodeTraverser's per-node overrides to round-trip correctly.
  Expr::EvalResult ER;
  if (!E->getType()->isPointerType() && E->EvaluateAsInt(ER, Ctx) &&
      ER.Val.isInt()) {
    llvm::APSInt I = ER.Val.getInt();
    int64_t V = I.isSigned() ? I.getSExtValue()
                             : static_cast<int64_t>(I.getZExtValue());
    emitSyntheticIntegerLiteralBody(V, "int");
    return;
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
  auto &OB = NodeDumper.OB;
  OB.attribute("kind", "IntegerLiteral");
  OB.attribute("type", TypeName.str());
  OB.attribute("value", std::to_string(V));
}

void JSONDumper::emitSyntheticDim3CtorBody(const cuda_launch::Dim3Axes &A,
                                           ASTContext &Ctx) {
  auto &OB = NodeDumper.OB;
  OB.attribute("kind", "CXXConstructExpr");
  OB.attribute("type", "dim3");
  emitAxisChild(A.X, A, "x", Ctx);
  emitAxisChild(A.Y, A, "y", Ctx);
  emitAxisChild(A.Z, A, "z", Ctx);
}

void JSONDumper::emitSyntheticMemberAxisBody(StringRef VarName,
                                             StringRef AxisName) {
  auto &OB = NodeDumper.OB;
  OB.attribute("kind", "MemberExpr");
  OB.attribute("type", "unsigned int");
  OB.attribute("name", AxisName.str());
  std::string VarNameOwned = VarName.str();
  NodeDumper.AddChild([this, VarNameOwned = std::move(VarNameOwned)] {
    auto &OB = NodeDumper.OB;
    OB.attribute("kind", "DeclRefExpr");
    OB.attribute("type", "dim3");
    OB.attributeObject("referencedDecl", [&] {
      OB.attribute("kind", "VarDecl");
      OB.attribute("name", VarNameOwned);
      OB.attribute("type", "dim3");
    });
  });
}

void JSONDumper::emitStmtAsIsInline(const Stmt *S) {
  // A SubstNonTypeTemplateParmExpr is a transparent wrapper around a concrete
  // substituted value. This "attributes + manual child recursion" emission
  // would give it inner=[replacement] (1 item), but the round-trip contract
  // for this node is inner=[NonTypeTemplateParmDecl; value] (2 items) —
  // produced only by the ASTNodeTraverser's per-node override, which this
  // path bypasses. Emit the replacement in its place, consistent with
  // resolving the expression to its value (and with the const-fold paths in
  // emitResolvedExprBody / emitSubstitutedExprBody). Reached e.g. via a
  // path-condition conjunct that is itself a non-type template parameter
  // (`if (transposed)` in an instantiated host function — see cpy.cu).
  if (const auto *S2 = dyn_cast_or_null<SubstNonTypeTemplateParmExpr>(S)) {
    emitStmtAsIsInline(S2->getReplacement());
    return;
  }
  NodeDumper.Visit(S);
  if (!S)
    return;

  // The per-node override. Several nodes reach the dump only through it, and
  // not through children(): a LambdaExpr's closure CXXRecordDecl, an
  // InitListExpr's array filler, a BlockExpr's BlockDecl. Omitting this call
  // is what made a lambda spliced into a launch argument or a const binding
  // come out without its closure class, while the same LambdaExpr in the host
  // function body carried one -- the same node, two shapes, one dump.
  ConstStmtVisitor<JSONDumper>::Visit(S);

  // Nodes whose override dumps their children itself; recursing here as well
  // would emit them twice. The upstream list also names OpenACC and SYCL
  // statements, left out because they postdate the LLVM versions this builds
  // against and no expression splices to one.
  if (isa<DeclStmt, GenericSelectionExpr, RequiresExpr>(S))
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
        auto &OB = NodeDumper.OB;
        OB.attribute("kind", "ConstBindings");
        for (const auto &B : Owned) {
          NodeDumper.AddChild([this, B, &Ctx] {
            auto &OB = NodeDumper.OB;
            OB.attribute("kind", "ConstBinding");
            OB.attribute("name", B.Decl->getNameAsString());
            OB.attribute("type", B.Decl->getType().getAsString());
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
  auto &OB = NodeDumper.OB;
  OB.attribute("kind", "BinaryOperator");
  OB.attribute("type", "bool");
  OB.attribute("opcode", "&&");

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

void JSONDumper::emitSwitchConjunctBody(const Expr *Cond,
                                        llvm::ArrayRef<int64_t> Values,
                                        bool Exclude) {
  auto &OB = NodeDumper.OB;
  OB.attribute("kind", "BinaryOperator");
  OB.attribute("type", "bool");
  if (Values.size() == 1) {
    OB.attribute("opcode", Exclude ? "!=" : "==");
    NodeDumper.AddChild([this, Cond] { emitStmtAsIsInline(Cond); });
    int64_t V = Values.front();
    NodeDumper.AddChild([this, V] { emitSyntheticIntegerLiteralBody(V); });
    return;
  }
  OB.attribute("opcode", Exclude ? "&&" : "||");
  std::vector<int64_t> Init(Values.begin(), Values.end() - 1);
  int64_t Last = Values.back();
  NodeDumper.AddChild([this, Cond, Init = std::move(Init), Exclude] {
    emitSwitchConjunctBody(Cond, Init, Exclude);
  });
  NodeDumper.AddChild([this, Cond, Last, Exclude] {
    emitSwitchConjunctBody(Cond, llvm::ArrayRef<int64_t>(Last), Exclude);
  });
}

void JSONDumper::emitConjunctChild(
    const cuda_launch::LaunchRecord::PathConjunct &PC) {
  using Kind = cuda_launch::LaunchRecord::PathConjunct::Kind;
  if (PC.K == Kind::Switch) {
    emitSwitchConjunctBody(PC.Cond, PC.Values, PC.Exclude);
    return;
  }
  if (PC.K == Kind::Ge || PC.K == Kind::Le) {
    emitSyntheticCompareBody(PC.Var, PC.Bound, PC.K == Kind::Ge);
    return;
  }
  if (PC.Negated) {
    emitSyntheticUnaryNotBody(PC.Cond);
    return;
  }
  emitStmtAsIsInline(PC.Cond);
}

void JSONDumper::emitSyntheticUnaryNotBody(const Expr *Sub) {
  auto &OB = NodeDumper.OB;
  OB.attribute("kind", "UnaryOperator");
  OB.attribute("type", "bool");
  OB.attribute("opcode", "!");
  NodeDumper.AddChild([this, Sub] { emitStmtAsIsInline(Sub); });
}

void JSONDumper::emitSyntheticCompareBody(const VarDecl *Var,
                                          const Expr *Bound, bool IsGe) {
  auto &OB = NodeDumper.OB;
  OB.attribute("kind", "BinaryOperator");
  OB.attribute("type", "bool");
  OB.attribute("opcode", IsGe ? ">=" : "<=");
  // LHS: synthetic DeclRefExpr to Var. No source range — this node was
  // not in the original AST. Mirrors the field set Clang's JSONNodeDumper
  // emits for a real DeclRefExpr, minus the location data.
  std::string VarName = Var ? Var->getNameAsString() : std::string();
  std::string VarType =
      Var ? Var->getType().getAsString() : std::string("int");
  NodeDumper.AddChild([this, VarName, VarType] {
    auto &OB = NodeDumper.OB;
    OB.attribute("kind", "DeclRefExpr");
    OB.attribute("type", VarType);
    OB.attributeObject("referencedDecl", [&] {
      OB.attribute("kind", "VarDecl");
      OB.attribute("name", VarName);
      OB.attribute("type", VarType);
    });
  });
  NodeDumper.AddChild([this, Bound] { emitStmtAsIsInline(Bound); });
}
