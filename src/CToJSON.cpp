#include <memory>
#include <sstream>

// Declares clang::SyntaxOnlyAction.
#include "clang/Frontend/FrontendActions.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/Tooling.h"
// Declares llvm::cl::extrahelp.
#include "llvm/Support/CommandLine.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/AST/RecursiveASTVisitor.h"

#include "JSONNodeDumper.h"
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

class JSONPrinter : public ASTConsumer,
                public RecursiveASTVisitor<JSONPrinter> {
  typedef RecursiveASTVisitor<JSONPrinter> base;

public:
  JSONPrinter(std::unique_ptr<raw_ostream> Out)
      : Out(Out ? *Out : llvm::outs()),
       OwnedOut(std::move(Out))
      {}

  void HandleTranslationUnit(ASTContext &Context) override {
    TranslationUnitDecl *D = Context.getTranslationUnitDecl();
    if (D) {
      auto &Context = D->getASTContext();
      JSONDumper P(Out, Context);
      P.Visit(D);
    } else {
      base::TraverseDecl(D);
    }
  }

private:

  raw_ostream &Out;
  std::unique_ptr<raw_ostream> OwnedOut;
};

struct PrinterFactory {

  PrinterFactory(std::unique_ptr<raw_ostream> Out) : Out(std::move(Out))
    {}

  PrinterFactory() : Out(nullptr) {}

  std::unique_ptr<clang::ASTConsumer> newASTConsumer() {
    return llvm::make_unique<JSONPrinter>(std::move(Out));
  }

  private:

  std::unique_ptr<raw_ostream> Out;
};


int main(int argc, const char **argv) {
  CommonOptionsParser OptionsParser(argc, argv, AppCategory);
  ClangTool Tool(OptionsParser.getCompilations(),
                 OptionsParser.getSourcePathList());
  std::error_code EC;
  PrinterFactory ac(llvm::make_unique<llvm::raw_fd_ostream>("out.json", EC));
  return Tool.run(newFrontendActionFactory(&ac).get());
}