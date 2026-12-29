// unittests/ASTMatchers/ASTMatchersInternalTest.cpp - AST matcher unit tests //
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ASTMatchersTest.h"
#include "clang/AST/PrettyPrinter.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/Tooling/Tooling.h"
#include "llvm/TargetParser/Host.h"
#include "llvm/TargetParser/Triple.h"
#include "llvm/Testing/Support/SupportHelpers.h"
#include "gtest/gtest.h"

namespace clang {
namespace ast_matchers {
using internal::DynTypedMatcher;

#if GTEST_HAS_DEATH_TEST
TEST(HasNameDeathTest, DiesOnEmptyName) {
  ASSERT_DEBUG_DEATH({
    DeclarationMatcher HasEmptyName = recordDecl(hasName(""));
    EXPECT_TRUE(notMatches("class X {};", HasEmptyName));
  }, "");
}

TEST(HasNameDeathTest, DiesOnEmptyPattern) {
  ASSERT_DEBUG_DEATH({
      DeclarationMatcher HasEmptyName = recordDecl(matchesName(""));
      EXPECT_TRUE(notMatches("class X {};", HasEmptyName));
    }, "");
}

// FIXME Re-enable these tests without breaking standalone builds.
#if 0
// FIXME: Figure out why back traces aren't being generated on clang builds on
// windows.
#if ENABLE_BACKTRACES && (!defined(_MSC_VER) || !defined(__clang__))

AST_MATCHER(Decl, causeCrash) {
  abort();
  return true;
}

TEST(MatcherCrashDeathTest, CrashOnMatcherDump) {
  llvm::EnablePrettyStackTrace();
  auto Matcher = testing::HasSubstr(
      "ASTMatcher: Matching '<unknown>' against:\n\tFunctionDecl foo : "
      "<input.cc:1:1, col:10>");
  ASSERT_DEATH(matches("void foo();", functionDecl(causeCrash())), Matcher);
}

template <typename MatcherT>
static void crashTestNodeDump(MatcherT Matcher,
                              ArrayRef<StringRef> MatchedNodes,
                              StringRef Against, StringRef Code) {
  llvm::EnablePrettyStackTrace();
  MatchFinder Finder;

  struct CrashCallback : public MatchFinder::MatchCallback {
    void run(const MatchFinder::MatchResult &Result) override { abort(); }
    std::optional<TraversalKind> getCheckTraversalKind() const override {
      return TK_IgnoreUnlessSpelledInSource;
    }
    StringRef getID() const override { return "CrashTester"; }
  } Callback;
  Finder.addMatcher(std::move(Matcher), &Callback);
  if (MatchedNodes.empty()) {
    ASSERT_DEATH(tooling::runToolOnCode(
                     newFrontendActionFactory(&Finder)->create(), Code),
                 testing::HasSubstr(
                     ("ASTMatcher: Processing 'CrashTester' against:\n\t" +
                      Against + "\nNo bound nodes")
                         .str()));
  } else {
    std::vector<testing::PolymorphicMatcher<
        testing::internal::HasSubstrMatcher<std::string>>>
        Matchers;
    Matchers.reserve(MatchedNodes.size());
    for (auto Node : MatchedNodes) {
      Matchers.push_back(testing::HasSubstr(Node.str()));
    }
    auto CrashMatcher = testing::AllOf(
        testing::HasSubstr(
            ("ASTMatcher: Processing 'CrashTester' against:\n\t" + Against +
             "\n--- Bound Nodes Begin ---")
                .str()),
        testing::HasSubstr("--- Bound Nodes End ---"),
        testing::AllOfArray(Matchers));

    ASSERT_DEATH(tooling::runToolOnCode(
                     newFrontendActionFactory(&Finder)->create(), Code),
                 CrashMatcher);
  }
}
TEST(MatcherCrashDeathTest, CrashOnCallbackDump) {
  crashTestNodeDump(forStmt(), {}, "ForStmt : <input.cc:1:14, col:21>",
                    "void foo() { for(;;); }");
  crashTestNodeDump(
      forStmt(hasLoopInit(declStmt(hasSingleDecl(
                                       varDecl(hasType(qualType().bind("QT")),
                                               hasType(type().bind("T")),
                                               hasInitializer(
                                                   integerLiteral().bind("IL")))
                                           .bind("VD")))
                              .bind("DS")))
          .bind("FS"),
      {"FS - { ForStmt : <input.cc:3:5, line:4:5> }",
       "DS - { DeclStmt : <input.cc:3:10, col:19> }",
       "IL - { IntegerLiteral : <input.cc:3:18> }", "QT - { QualType : int }",
       "T - { BuiltinType : int }",
       "VD - { VarDecl I : <input.cc:3:10, col:18> }"},
      "ForStmt : <input.cc:3:5, line:4:5>",
      R"cpp(
  void foo() {
    for (int I = 0; I < 5; ++I) {
    }
  }
  )cpp");
  crashTestNodeDump(
      cxxRecordDecl(hasMethod(cxxMethodDecl(hasName("operator+")).bind("Op+")))
          .bind("Unnamed"),
      {"Unnamed - { CXXRecordDecl (anonymous) : <input.cc:1:1, col:36> }",
       "Op+ - { CXXMethodDecl (anonymous struct)::operator+ : <input.cc:1:10, "
       "col:29> }"},
      "CXXRecordDecl (anonymous) : <input.cc:1:1, col:36>",
      "struct { int operator+(int) const; } Unnamed;");
  crashTestNodeDump(
      cxxRecordDecl(hasMethod(cxxConstructorDecl(isDefaulted()).bind("Ctor")),
                    hasMethod(cxxDestructorDecl(isDefaulted()).bind("Dtor"))),
      {"Ctor - { CXXConstructorDecl Foo::Foo : <input.cc:1:14, col:28> }",
       "Dtor - { CXXDestructorDecl Foo::~Foo : <input.cc:1:31, col:46> }"},
      "CXXRecordDecl Foo : <input.cc:1:1, col:49>",
      "struct Foo { Foo() = default; ~Foo() = default; };");
}
#endif // ENABLE_BACKTRACES
#endif
#endif

TEST(ConstructVariadic, MismatchedTypes_Regression) {
  EXPECT_TRUE(
      matches("const int a = 0;", internal::DynTypedMatcher::constructVariadic(
                                      internal::DynTypedMatcher::VO_AnyOf,
                                      ASTNodeKind::getFromNodeKind<QualType>(),
                                      {isConstQualified(), arrayType()})
                                      .convertTo<QualType>()));
}

// For testing AST_MATCHER_P().
AST_MATCHER_P(Decl, just, internal::Matcher<Decl>, AMatcher) {
  // Make sure all special variables are used: node, match_finder,
  // bound_nodes_builder, and the parameter named 'AMatcher'.
  return AMatcher.matches(Node, Finder, Builder);
}

TEST(AstMatcherPMacro, Works) {
  DeclarationMatcher HasClassB = just(has(recordDecl(hasName("B")).bind("b")));

  EXPECT_TRUE(matchAndVerifyResultTrue("class A { class B {}; };",
      HasClassB, std::make_unique<VerifyIdIsBoundTo<Decl>>("b")));

  EXPECT_TRUE(matchAndVerifyResultFalse("class A { class B {}; };",
      HasClassB, std::make_unique<VerifyIdIsBoundTo<Decl>>("a")));

  EXPECT_TRUE(matchAndVerifyResultFalse("class A { class C {}; };",
      HasClassB, std::make_unique<VerifyIdIsBoundTo<Decl>>("b")));
}

AST_POLYMORPHIC_MATCHER_P(polymorphicHas,
                          AST_POLYMORPHIC_SUPPORTED_TYPES(Decl, Stmt),
                          internal::Matcher<Decl>, AMatcher) {
  return Finder->matchesChildOf(
      Node, AMatcher, Builder,
      ASTMatchFinder::BK_First);
}

TEST(AstPolymorphicMatcherPMacro, Works) {
  DeclarationMatcher HasClassB =
      polymorphicHas(recordDecl(hasName("B")).bind("b"));

  EXPECT_TRUE(matchAndVerifyResultTrue("class A { class B {}; };",
      HasClassB, std::make_unique<VerifyIdIsBoundTo<Decl>>("b")));

  EXPECT_TRUE(matchAndVerifyResultFalse("class A { class B {}; };",
      HasClassB, std::make_unique<VerifyIdIsBoundTo<Decl>>("a")));

  EXPECT_TRUE(matchAndVerifyResultFalse("class A { class C {}; };",
      HasClassB, std::make_unique<VerifyIdIsBoundTo<Decl>>("b")));

  StatementMatcher StatementHasClassB =
      polymorphicHas(recordDecl(hasName("B")));

  EXPECT_TRUE(matches("void x() { class B {}; }", StatementHasClassB));
}

TEST(MatchFinder, CheckProfiling) {
  MatchFinder::MatchFinderOptions Options;
  llvm::StringMap<llvm::TimeRecord> Records;
  Options.CheckProfiling.emplace(Records);
  MatchFinder Finder(std::move(Options));

  struct NamedCallback : public MatchFinder::MatchCallback {
    void run(const MatchFinder::MatchResult &Result) override {}
    StringRef getID() const override { return "MyID"; }
  } Callback;
  Finder.addMatcher(decl(), &Callback);
  std::unique_ptr<FrontendActionFactory> Factory(
      newFrontendActionFactory(&Finder));
  ASSERT_TRUE(tooling::runToolOnCode(Factory->create(), "int x;"));

  EXPECT_EQ(1u, Records.size());
  EXPECT_EQ("MyID", Records.begin()->getKey());
}

class VerifyStartOfTranslationUnit : public MatchFinder::MatchCallback {
public:
  VerifyStartOfTranslationUnit() : Called(false) {}
  void run(const MatchFinder::MatchResult &Result) override {
    EXPECT_TRUE(Called);
  }
  void onStartOfTranslationUnit() override { Called = true; }
  bool Called;
};

TEST(MatchFinder, InterceptsStartOfTranslationUnit) {
  MatchFinder Finder;
  VerifyStartOfTranslationUnit VerifyCallback;
  Finder.addMatcher(decl(), &VerifyCallback);
  std::unique_ptr<FrontendActionFactory> Factory(
      newFrontendActionFactory(&Finder));
  ASSERT_TRUE(tooling::runToolOnCode(Factory->create(), "int x;"));
  EXPECT_TRUE(VerifyCallback.Called);

  VerifyCallback.Called = false;
  std::unique_ptr<ASTUnit> AST(tooling::buildASTFromCode("int x;"));
  ASSERT_TRUE(AST.get());
  Finder.matchAST(AST->getASTContext());
  EXPECT_TRUE(VerifyCallback.Called);
}

class VerifyEndOfTranslationUnit : public MatchFinder::MatchCallback {
public:
  VerifyEndOfTranslationUnit() : Called(false) {}
  void run(const MatchFinder::MatchResult &Result) override {
    EXPECT_FALSE(Called);
  }
  void onEndOfTranslationUnit() override { Called = true; }
  bool Called;
};

TEST(MatchFinder, InterceptsEndOfTranslationUnit) {
  MatchFinder Finder;
  VerifyEndOfTranslationUnit VerifyCallback;
  Finder.addMatcher(decl(), &VerifyCallback);
  std::unique_ptr<FrontendActionFactory> Factory(
      newFrontendActionFactory(&Finder));
  ASSERT_TRUE(tooling::runToolOnCode(Factory->create(), "int x;"));
  EXPECT_TRUE(VerifyCallback.Called);

  VerifyCallback.Called = false;
  std::unique_ptr<ASTUnit> AST(tooling::buildASTFromCode("int x;"));
  ASSERT_TRUE(AST.get());
  Finder.matchAST(AST->getASTContext());
  EXPECT_TRUE(VerifyCallback.Called);
}

TEST(Matcher, matchOverEntireASTContext) {
  std::unique_ptr<ASTUnit> AST =
      clang::tooling::buildASTFromCode("struct { int *foo; };");
  ASSERT_TRUE(AST.get());
  auto PT = selectFirst<PointerType>(
      "x", match(pointerType().bind("x"), AST->getASTContext()));
  EXPECT_NE(nullptr, PT);
}

TEST(DynTypedMatcherTest, TraversalKindForwardsToImpl) {
  auto M = DynTypedMatcher(decl());
  EXPECT_FALSE(M.getTraversalKind());

  M = DynTypedMatcher(traverse(TK_AsIs, decl()));
  EXPECT_THAT(M.getTraversalKind(), llvm::ValueIs(TK_AsIs));
}

TEST(DynTypedMatcherTest, ConstructWithTraversalKindSetsTK) {
  auto M = DynTypedMatcher(decl()).withTraversalKind(TK_AsIs);
  EXPECT_THAT(M.getTraversalKind(), llvm::ValueIs(TK_AsIs));
}

TEST(DynTypedMatcherTest, ConstructWithTraversalKindOverridesNestedTK) {
  auto M = DynTypedMatcher(decl()).withTraversalKind(TK_AsIs).withTraversalKind(
      TK_IgnoreUnlessSpelledInSource);
  EXPECT_THAT(M.getTraversalKind(),
              llvm::ValueIs(TK_IgnoreUnlessSpelledInSource));
}

AST_MATCHER_P(Stmt, recordTraversalKind, std::vector<clang::TraversalKind> *,
              Kinds) {
  Kinds->push_back(
      Finder->getASTContext().getParentMapContext().getTraversalKind());
  return true;
}

// A matcher without a traversal kind of its own is matched in the surrounding
// one, which a nested matcher with its own leaves as it was.
TEST(DynTypedMatcherTest, MatchesInOwnOrSurroundingTraversalKind) {
  std::unique_ptr<ASTUnit> AST =
      tooling::buildASTFromCode("void f(short S) { int I = S; }");
  ASSERT_TRUE(AST.get());
  ASTContext &Context = AST->getASTContext();

  std::vector<TraversalKind> Kinds;
  const auto Record = recordTraversalKind(&Kinds);
  const auto Matcher = varDecl(hasInitializer(
      expr(Record, expr().bind("surrounding"),
           traverse(TK_IgnoreUnlessSpelledInSource,
                    expr(Record, expr().bind("spelled"),
                         traverse(TK_AsIs, expr(Record)), expr(Record))),
           expr(Record))));
  const auto Kind = [&](StringRef ID) {
    const auto *Found = selectFirst<Expr>(ID, match(Matcher, Context));
    return Found ? StringRef(Found->getStmtClassName()) : "";
  };

  EXPECT_EQ("ImplicitCastExpr", Kind("surrounding"));
  EXPECT_EQ("DeclRefExpr", Kind("spelled"));
  Kinds.clear();
  match(Matcher, Context);
  const std::vector<TraversalKind> InAsIs = {
      TK_AsIs, TK_IgnoreUnlessSpelledInSource, TK_AsIs,
      TK_IgnoreUnlessSpelledInSource, TK_AsIs};
  EXPECT_EQ(InAsIs, Kinds);
  EXPECT_EQ(TK_AsIs, Context.getParentMapContext().getTraversalKind());

  TraversalKindScope Scope(Context, TK_IgnoreUnlessSpelledInSource);
  EXPECT_EQ("DeclRefExpr", Kind("surrounding"));
  Kinds.clear();
  match(Matcher, Context);
  const std::vector<TraversalKind> InSpelled = {
      TK_IgnoreUnlessSpelledInSource, TK_IgnoreUnlessSpelledInSource, TK_AsIs,
      TK_IgnoreUnlessSpelledInSource, TK_IgnoreUnlessSpelledInSource};
  EXPECT_EQ(InSpelled, Kinds);
  EXPECT_EQ(TK_IgnoreUnlessSpelledInSource,
            Context.getParentMapContext().getTraversalKind());
}

#if GTEST_HAS_DEATH_TEST && !defined(NDEBUG)
AST_MATCHER(Stmt, leavesAnotherTraversalKind) {
  Finder->getASTContext().getParentMapContext().setTraversalKind(
      TK_IgnoreUnlessSpelledInSource);
  return true;
}

TEST(DynTypedMatcherDeathTest, MatcherLeavesAnotherTraversalKind) {
  std::unique_ptr<ASTUnit> AST = tooling::buildASTFromCode("void f() {}");
  ASSERT_TRUE(AST.get());
  EXPECT_DEATH(match(stmt(leavesAnotherTraversalKind()), AST->getASTContext()),
               "a matcher must leave the traversal kind as it found it");
}
#endif

TEST(MatchFinder, AddMatcherOverloadsHonorTraversalKind) {
  StringRef Code = R"cpp(
    struct B {};
    struct C : B {
      C() {}
    };
  )cpp";

  // C() has an implicit initializer for B.
  auto Matcher = cxxCtorInitializer(isBaseInitializer());

  {
    bool Matched = false;
    MatchFinder Finder;
    struct TestCallback : public MatchFinder::MatchCallback {
      std::optional<TraversalKind> TK;
      bool *Matched;
      TestCallback(std::optional<TraversalKind> TK, bool *Matched)
          : TK(TK), Matched(Matched) {}
      void run(const MatchFinder::MatchResult &Result) override {
        *Matched = true;
      }
      std::optional<TraversalKind> getCheckTraversalKind() const override {
        return TK;
      }
    } Callback(TK_IgnoreUnlessSpelledInSource, &Matched);
    Finder.addMatcher(Matcher, &Callback);
    std::unique_ptr<FrontendActionFactory> Factory(
        newFrontendActionFactory(&Finder));
    ASSERT_TRUE(tooling::runToolOnCode(Factory->create(), Code));
    EXPECT_FALSE(Matched) << "Matcher not using specified TraversalKind, "
                             "TK_IgnoreUnlessSpelledInSource";
  }
}

// Each matcher is tried on the nodes that a traversal in its kind visits, in
// the order the matchers were added, also where those of both kinds are mixed.
TEST(MatchFinder, TriesEachMatcherInItsTraversalKind) {
  // The instance of copy isn't spelled in the source. The variable of the loop
  // is visited twice, once for each traversal kind. The conversion is a node
  // that IgnoreUnlessSpelledInSource gives another one for.
  std::unique_ptr<ASTUnit> AST = tooling::buildASTFromCode(R"cpp(
    template <typename T> T copy(T V) { return V; }
    int I = copy(1);
    void loop(int (&Values)[2]) { for (int Value : Values); }
    void convert(short S) { int Converted = S; }
  )cpp");
  ASSERT_TRUE(AST.get());

  struct LogCallback : public MatchFinder::MatchCallback {
    LogCallback(StringRef Name, std::optional<TraversalKind> TK,
                std::vector<std::string> &Log)
        : Name(Name), TK(TK), Log(Log) {}
    void run(const MatchFinder::MatchResult &Result) override {
      Log.push_back(
          (Name + " " +
           Result.Nodes.getMap().at("node").getNodeKind().asStringRef())
              .str());
    }
    std::optional<TraversalKind> getCheckTraversalKind() const override {
      return TK;
    }
    StringRef Name;
    std::optional<TraversalKind> TK;
    std::vector<std::string> &Log;
  };

  std::vector<std::string> Log;
  LogCallback Callbacks[] = {
      {"spelled", TK_IgnoreUnlessSpelledInSource, Log},
      {"surrounding", std::nullopt, Log},
      {"as-is", TK_AsIs, Log},
      {"spelled again", TK_IgnoreUnlessSpelledInSource, Log}};
  MatchFinder Finder;
  for (LogCallback &Callback : Callbacks) {
    Finder.addMatcher(returnStmt().bind("node"), &Callback);
    Finder.addMatcher(varDecl(hasName("Value")).bind("node"), &Callback);
    Finder.addMatcher(
        implicitCastExpr(hasCastKind(CK_IntegralCast)).bind("node"), &Callback);
  }

  ASTContext &Context = AST->getASTContext();
  Finder.matchAST(Context);
  const std::vector<std::string> InAsIs = {
      // Of the template.
      "spelled ReturnStmt", "surrounding ReturnStmt", "as-is ReturnStmt",
      "spelled again ReturnStmt",
      // Of its instance.
      "surrounding ReturnStmt", "as-is ReturnStmt",
      // As the loop is spelled, and as it is.
      "spelled VarDecl", "spelled again VarDecl", "surrounding VarDecl",
      "as-is VarDecl",
      // Only as it is.
      "surrounding ImplicitCastExpr", "as-is ImplicitCastExpr"};
  EXPECT_EQ(InAsIs, Log);

  Log.clear();
  TraversalKindScope Scope(Context, TK_IgnoreUnlessSpelledInSource);
  Finder.matchAST(Context);
  const std::vector<std::string> InSpelled = {
      "spelled ReturnStmt",       "surrounding ReturnStmt", "as-is ReturnStmt",
      "spelled again ReturnStmt", "as-is ReturnStmt",       "spelled VarDecl",
      "surrounding VarDecl",      "spelled again VarDecl",  "as-is VarDecl",
      "as-is ImplicitCastExpr"};
  EXPECT_EQ(InSpelled, Log);
}

TEST(IsInlineMatcher, IsInline) {
  EXPECT_TRUE(matches("void g(); inline void f();",
                      functionDecl(isInline(), hasName("f"))));
  EXPECT_TRUE(matches("namespace n { inline namespace m {} }",
                      namespaceDecl(isInline(), hasName("m"))));
  EXPECT_TRUE(matches("inline int Foo = 5;",
                      varDecl(isInline(), hasName("Foo")), {Lang_CXX17}));
}

// FIXME: Figure out how to specify paths so the following tests pass on
// Windows.
#ifndef _WIN32

TEST(Matcher, IsExpansionInMainFileMatcher) {
  EXPECT_TRUE(matches("class X {};",
                      recordDecl(hasName("X"), isExpansionInMainFile())));
  EXPECT_TRUE(notMatches("", recordDecl(isExpansionInMainFile())));
  FileContentMappings M;
  M.push_back(std::make_pair("/other", "class X {};"));
  EXPECT_TRUE(matchesConditionally("#include <other>\n",
                                   recordDecl(isExpansionInMainFile()), false,
                                   {"-isystem/"}, M));
}

TEST(Matcher, IsExpansionInSystemHeader) {
  FileContentMappings M;
  M.push_back(std::make_pair("/other", "class X {};"));
  EXPECT_TRUE(matchesConditionally("#include \"other\"\n",
                                   recordDecl(isExpansionInSystemHeader()),
                                   true, {"-isystem/"}, M));
  EXPECT_TRUE(matchesConditionally("#include \"other\"\n",
                                   recordDecl(isExpansionInSystemHeader()),
                                   false, {"-I/"}, M));
  EXPECT_TRUE(notMatches("class X {};",
                         recordDecl(isExpansionInSystemHeader())));
  EXPECT_TRUE(notMatches("", recordDecl(isExpansionInSystemHeader())));
}

TEST(Matcher, IsExpansionInFileMatching) {
  FileContentMappings M;
  M.push_back(std::make_pair("/foo", "class A {};"));
  M.push_back(std::make_pair("/bar", "class B {};"));
  EXPECT_TRUE(matchesConditionally(
      "#include <foo>\n"
      "#include <bar>\n"
      "class X {};",
      recordDecl(isExpansionInFileMatching("b.*"), hasName("B")), true,
      {"-isystem/"}, M));
  EXPECT_TRUE(matchesConditionally(
      "#include <foo>\n"
      "#include <bar>\n"
      "class X {};",
      recordDecl(isExpansionInFileMatching("f.*"), hasName("X")), false,
      {"-isystem/"}, M));
}

#endif // _WIN32

} // end namespace ast_matchers
} // end namespace clang
