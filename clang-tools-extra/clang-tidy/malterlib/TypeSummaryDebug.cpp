//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "TypeSummaryDebug.h"
#include "ASTSnapshot.h"
#include "AnnotationVerifier.h"
#include "CoroutineUtils.h"
#include "FlowLowering.h"
#include "TypeSummary.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/Basic/SourceManager.h"
#include <map>
#include <set>

namespace clang::tidy::malterlib::flow {

static const char *yesNo(bool bValue) { return bValue ? "yes" : "no"; }

static llvm::StringRef accessorName(EAccessor Accessor) {
  switch (Accessor) {
  case EAccessor::None:
    return "none";
  case EAccessor::Iterating:
    return "iterating";
  case EAccessor::Element:
    return "element";
  case EAccessor::Key:
    return "key";
  }
  return "?";
}

/// The test aliases of the main file (TypeSummaryDebug.h), in order.
static void dumpTestAliases(ASTContext &Context, CTypeSummary &Summary,
                            llvm::raw_ostream &Out) {
  const SourceManager &SM = Context.getSourceManager();
  std::vector<const TypedefNameDecl *> Aliases;
  std::vector<const DeclContext *> Work{Context.getTranslationUnitDecl()};
  while (!Work.empty()) {
    const DeclContext *At = Work.back();
    Work.pop_back();
    for (const Decl *Each : snapshotOf(At->decls())) {
      if (const auto *Namespace = dyn_cast<NamespaceDecl>(Each))
        Work.push_back(Namespace);
      const auto *Alias = dyn_cast<TypedefNameDecl>(Each);
      if (Alias && Alias->getIdentifier() &&
          SM.isInMainFile(SM.getExpansionLoc(Alias->getLocation())) &&
          Alias->getName().starts_with("Test"))
        Aliases.push_back(Alias);
    }
  }
  llvm::sort(Aliases, [&](const TypedefNameDecl *Left,
                          const TypedefNameDecl *Right) {
    return SM.isBeforeInTranslationUnit(Left->getLocation(),
                                        Right->getLocation());
  });
  for (const TypedefNameDecl *Alias : Aliases) {
    const StringRef Name = Alias->getName();
    const QualType Type = Alias->getUnderlyingType();
    llvm::SmallVector<QualType, 2> Arguments;
    if (const auto *Given = Type->getAs<TemplateSpecializationType>())
      for (const TemplateArgument &Argument : Given->template_arguments())
        if (Argument.getKind() == TemplateArgument::Type)
          Arguments.push_back(Argument.getAsType());
    auto Label = [&](StringRef Prefix) {
      return Name.drop_front(Prefix.size()).str();
    };
    if (Name.starts_with("TestType_")) {
      Out << "type " << Label("TestType_") << " = "
          << Type.getAsString(Context.getPrintingPolicy()) << "\n";
      Summary.dump(Type, Out);
    } else if (Name.starts_with("TestHold_") && Arguments.size() == 2) {
      Out << "hold " << Label("TestHold_") << ": can-hold "
          << yesNo(Summary.canHold(Arguments[0], Arguments[1])) << "; related "
          << yesNo(Summary.relatedTo(Arguments[0], Arguments[1]))
          << "; can-give-back "
          << yesNo(Summary.canGiveBack(Arguments[0], Arguments[1])) << "\n";
    } else if (Name.starts_with("TestPath_") && Arguments.size() == 2) {
      Out << "path " << Label("TestPath_") << ": not-replaceable "
          << yesNo(Summary.notReplaceableDownTo(
                 Arguments[0]->getAsCXXRecordDecl(),
                 Arguments[1]->getAsCXXRecordDecl()))
          << "\n";
    } else if (Name.starts_with("TestAccessors_") && Arguments.size() == 1) {
      Out << "accessors " << Label("TestAccessors_") << "\n";
      if (const CXXRecordDecl *Owner = Arguments[0]->getAsCXXRecordDecl();
          Owner && Owner->hasDefinition()) {
        for (const Decl *Member : snapshotOf(Owner->getDefinition()->decls())) {
          if (const auto *Method = dyn_cast<CXXMethodDecl>(Member);
              Method && !Method->isImplicit() && Method->getIdentifier())
            Out << "  " << Method->getName() << ": "
                << accessorName(Summary.accessorOf(Method, Arguments[0]))
                << "\n";
          if (const auto *Nested = dyn_cast<CXXRecordDecl>(Member);
              Nested && !Nested->isImplicit() && Nested->getIdentifier())
            Out << "  iterator " << Nested->getName() << ": "
                << yesNo(Summary.isIteratorOf(
                       Context.getCanonicalTagType(Nested), Arguments[0]))
                << "\n";
        }
      }
    } else if (Name.starts_with("TestCopies_") && Arguments.size() == 2) {
      const CXXRecordDecl *Collection = Arguments[0]->getAsCXXRecordDecl();
      const CCopiesOfEntries Copies =
          Summary.copiesOfEntries(Collection, Arguments[1]);
      Out << "copies " << Label("TestCopies_") << ": valid "
          << yesNo(Copies.bValid) << "; keys";
      for (const QualType Key : Copies.Keys)
        Out << " " << Key.getAsString(Context.getPrintingPolicy());
      Out << "; holds-by-value " << yesNo(Copies.bHoldsByValue)
          << "; const-slot "
          << yesNo(Summary.hasConstSlotMember(Collection, Arguments[1]))
          << "\n";
    }
  }
}

namespace {
/// The types a root mentions: of its places, and of the declarations its
/// instructions name (a callee's parameters and result, a member, a
/// variable), with the pointee of each pointer and reference.
struct CMentioned {
  std::vector<QualType> Types;
  std::set<const void *> Seen;
  void add(QualType Type) {
    for (int Depth = 0; !Type.isNull() && Depth < 4; ++Depth) {
      if (Type->isDependentType())
        return;
      if (Seen.insert(Type.getCanonicalType().getAsOpaquePtr()).second)
        Types.push_back(Type);
      if (!Type->isPointerType() && !Type->isReferenceType())
        return;
      Type = Type->getPointeeType();
    }
  }
  void add(const Decl *D) {
    if (const auto *Function = dyn_cast_or_null<FunctionDecl>(D)) {
      add(Function->getReturnType());
      for (const ParmVarDecl *Parameter : Function->parameters())
        add(Parameter->getType());
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Function))
        add(Method->getFunctionObjectParameterType());
    } else if (const auto *Value = dyn_cast_or_null<ValueDecl>(D))
      add(Value->getType());
  }
};
} // namespace

/// How many nodes \p Type has written out, up to \p Limit: clang's printer
/// takes as long as the text, which a type built as a graph makes huge.
static unsigned writtenSize(QualType Type, unsigned Limit,
                            llvm::DenseMap<const void *, unsigned> &Sizes) {
  if (Type.isNull())
    return 0;
  const void *Key = Type.getCanonicalType().getAsOpaquePtr();
  if (const auto It = Sizes.find(Key); It != Sizes.end())
    return It->second;
  Sizes[Key] = Limit;
  unsigned Size = 1;
  auto Add = [&](QualType Part) {
    Size = std::min(Limit, Size + writtenSize(Part, Limit, Sizes));
  };
  const QualType Canonical = Type.getCanonicalType();
  if (Canonical->isPointerType() || Canonical->isReferenceType() ||
      Canonical->isMemberPointerType())
    Add(Canonical->getPointeeType());
  else if (const auto *Function = Canonical->getAs<FunctionProtoType>()) {
    Add(Function->getReturnType());
    for (const QualType Parameter : Function->getParamTypes())
      Add(Parameter);
  } else if (const auto *Array = Canonical->getAsArrayTypeUnsafe())
    Add(Array->getElementType());
  else if (const CXXRecordDecl *Class = Canonical->getAsCXXRecordDecl())
    // Its template arguments, and those of the classes it is nested in.
    for (const DeclContext *At = Class; At; At = At->getParent())
      if (const auto *Specialization =
              dyn_cast<ClassTemplateSpecializationDecl>(At))
        for (const TemplateArgument &Argument :
             Specialization->getTemplateArgs().asArray()) {
          if (Argument.getKind() == TemplateArgument::Type)
            Add(Argument.getAsType());
          else if (Argument.getKind() == TemplateArgument::Pack)
            for (const TemplateArgument &Each : Argument.pack_elements()) {
              if (Each.getKind() == TemplateArgument::Type)
                Add(Each.getAsType());
              else
                Size = std::min(Limit, Size + 1);
            }
        }
  Sizes[Key] = Size;
  return Size;
}

/// Asks both the type summary and the older predicates (SOLVER.md §10).
static void compareTypes(ASTContext &Context, CTypeSummary &Summary,
                         llvm::raw_ostream &Out) {
  CMentioned Mentioned;
  CLoweringStats Stats;
  for (const CRoot &Root : rootsOf(Context)) {
    const std::unique_ptr<CFunctionIR> IR = lowerRoot(Root, Context, Stats);
    if (!IR)
      continue;
    Mentioned.add(IR->Owner);
    for (const CPlace &Place : IR->Places) {
      Mentioned.add(Place.Type);
      if (Place.Root != ERoot::Temporary && Place.Root != ERoot::Heap &&
          Place.Root != ERoot::Exception && Place.Root != ERoot::StaticLiteral)
        Mentioned.add(Place.anchorDecl());
      for (const CStep &Step : Place.Path)
        if (Step.Declaration && Step.Kind == EStep::Field)
          Mentioned.add(Step.Declaration);
    }
    for (const CBlock &Block : IR->Blocks)
      for (const CInstruction &Instruction : Block.Instructions)
        Mentioned.add(Instruction.Declaration);
  }
  const PrintingPolicy &Policy = Context.getPrintingPolicy();
  unsigned nCompared = 0;
  std::map<std::string, unsigned> Disagreements;
  llvm::DenseMap<const void *, unsigned> Sizes;
  auto Compare = [&](const char *Predicate, QualType Type, bool bNew,
                     bool bOld, std::string Why = {}) {
    if (bNew == bOld)
      return;
    // Why the new answer is what it is, when the summary tells it.
    if (!Summary.of(Type).Refused.empty())
      Why = "refused: " + Summary.of(Type).Refused;
    for (char &Each : Why)
      if (Each == '\n')
        Each = ' ';
    ++Disagreements[Predicate];
    Out << "types-disagree " << Predicate << " new=" << yesNo(bNew)
        << " old=" << yesNo(bOld) << " ";
    if (writtenSize(Type, 400, Sizes) >= 400)
      Out << "<a type of more than 400 parts>";
    else
      Out << Type.getCanonicalType().getAsString(Policy);
    if (!Why.empty())
      Out << " {" << Why << "}";
    Out << "\n";
  };
  std::set<const void *> Compared;
  for (const QualType Written : Mentioned.Types) {
    const QualType Type = Written.getNonReferenceType().getUnqualifiedType();
    if (Type->isVoidType() || Type->isFunctionType() ||
        Type->isDependentType() ||
        !Compared.insert(Type.getCanonicalType().getAsOpaquePtr()).second)
      continue;
    ++nCompared;
    Compare("plain-data", Type, Summary.plainData(Type),
            plainData(Type, Context), Summary.whyNotPlain(Type));
    Compare("cant-refer", Type, !Summary.canRefer(Type),
            cantRefer(Type, Context), Summary.whyRefers(Type));
    Compare("holds-callable", Type, Summary.holdsCallable(Type),
            holdsCallableAnywhere(Type, Context), Summary.whyCallable(Type));
    std::string WhyNotStatic;
    const bool bStatic = Summary.deeplyStatic(Type.withConst(), &WhyNotStatic);
    Compare("deeply-static", Type, bStatic,
            !deeplyStatic(Type.withConst(), Context).has_value(),
            WhyNotStatic);
    Compare("handle", Type, Summary.is(Type, KindHandle),
            isIteratorType(Written.getNonReferenceType()));
    if (Type->isRecordType()) {
      Compare("owner", Type, Summary.is(Type, KindOwner),
              isOwnerOfAnyKind(Type, Context) ||
                  isDeclaredOwnerType(Type, Context));
      Compare("stable-owner", Type, Summary.is(Type, KindStableOwner),
              isDeclaredOwnerType(Type, Context));
      if (const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
          Class && Class->hasDefinition())
        Compare("not-replaceable", Type, Summary.notReplaceable(Class),
                notReplaceable(Class));
    }
  }
  Out << "types-compared " << nCompared << "\n";
  for (const auto &[Predicate, Count] : Disagreements)
    Out << "types-disagreements " << Predicate << " " << Count << "\n";
}

void debugTypes(ASTContext &Context, llvm::StringRef Mode,
                llvm::raw_ostream &Out) {
  CTypeSummary Summary(Context);
  if (Mode == "types")
    dumpTestAliases(Context, Summary, Out);
  else if (Mode == "types-compare")
    compareTypes(Context, Summary, Out);
  Out.flush();
}

} // namespace clang::tidy::malterlib::flow
