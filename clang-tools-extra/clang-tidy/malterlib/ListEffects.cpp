//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ListEffects.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "CheckedAccess.h"
#include "CoroutineUtils.h"
#include "LibraryFunctions.h"
#include "MalterlibOptions.h"
#include "NamingUtils.h"
#include "OncePerTypeVisitor.h"
#include "StorageModel.h"
#include "WorkBudget.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/StringExtras.h"

namespace clang::tidy::malterlib {

/// Whether \p Class derives from \p Base, at any depth.
static bool derivesFromClass(const CXXRecordDecl *Class,
                             const CXXRecordDecl *Base) {
  if (!Class || !Class->hasDefinition())
    return false;
  const CXXRecordDecl *Target = Base->getCanonicalDecl();
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  llvm::SmallVector<const CXXRecordDecl *, 16> Worklist{Class};
  while (!Worklist.empty()) {
    const CXXRecordDecl *Current = Worklist.pop_back_val();
    if (!Current || !Current->hasDefinition())
      continue;
    for (const CXXBaseSpecifier &Specifier : Current->bases()) {
      const CXXRecordDecl *Next = Specifier.getType()->getAsCXXRecordDecl();
      if (!Next)
        continue;
      if (Next->getCanonicalDecl() == Target)
        return true;
      if (Visited.insert(Next->getCanonicalDecl()).second)
        Worklist.push_back(Next);
    }
  }
  return false;
}

/// Whether \p Record is the collection class \p Collection, a class derived
/// from it, or one it derives from.
static bool collectionClass(const CXXRecordDecl *Record,
                            const CXXRecordDecl *Collection) {
  if (!Record || !Collection)
    return false;
  return Record->getCanonicalDecl() == Collection->getCanonicalDecl() ||
         derivesFromClass(Record, Collection) ||
         derivesFromClass(Collection, Record);
}

bool changeableCollection(QualType Type, const CXXRecordDecl *Collection) {
  if (!Type->isReferenceType() && !Type->isPointerType())
    return false;
  const QualType Pointee = Type->getPointeeType();
  return !Pointee.isConstQualified() &&
         collectionClass(Pointee->getAsCXXRecordDecl(), Collection);
}

bool viewOf(QualType Type, const CXXRecordDecl *Collection) {
  llvm::SmallVector<QualType, 8> Work{
      QualType(Type.getNonReferenceType()->getBaseElementTypeUnsafe(), 0)};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const auto *Record = Work.pop_back_val()->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition() ||
        !Visited.insert(Record->getDefinition()).second)
      continue;
    Record = Record->getDefinition();
    // The collection itself by value isn't a view of it, but a copy.
    if (collectionClass(Record, Collection))
      continue;
    for (const FieldDecl *Member : Record->fields()) {
      const QualType Held = Member->getType();
      if (changeableCollection(Held, Collection))
        return true;
      if (!Held->isReferenceType() && !Held->isPointerType())
        Work.push_back(QualType(Held->getBaseElementTypeUnsafe(), 0));
    }
    for (const CXXBaseSpecifier &Base : Record->bases())
      Work.push_back(Base.getType());
  }
  return false;
}

const CXXRecordDecl *viewedCollection(QualType Type,
                                      const ASTContext &Context) {
  // Once per class (of the type's canonical element type).
  struct CViewed {
    llvm::DenseMap<const clang::Type *, const CXXRecordDecl *> Of;
  };
  const clang::Type *const Key =
      Type.getNonReferenceType()
          .getCanonicalType()
          ->getBaseElementTypeUnsafe()
          ->getCanonicalTypeInternal()
          .getTypePtr();
  auto &Cache = astCache<CViewed>(Context).Of;
  if (const auto It = Cache.find(Key); It != Cache.end())
    return It->second;
  const CXXRecordDecl *&Viewed = Cache[Key];
  Viewed = nullptr;
  llvm::SmallVector<QualType, 8> Work{
      QualType(Type.getNonReferenceType()->getBaseElementTypeUnsafe(), 0)};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const auto *Record = Work.pop_back_val()->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition() ||
        !Visited.insert(Record->getDefinition()).second)
      continue;
    Record = Record->getDefinition();
    // A listed container by value isn't a view, but a copy.
    if (isListedContainer(Context.getCanonicalTagType(Record), Context))
      continue;
    for (const FieldDecl *Member : Record->fields()) {
      const QualType Held = Member->getType();
      if (Held->isReferenceType() || Held->isPointerType()) {
        const QualType Pointee = Held->getPointeeType();
        if (!Pointee.isConstQualified() && Pointee->getAsCXXRecordDecl() &&
            isListedContainer(Pointee.getUnqualifiedType(), Context))
          return Viewed = Pointee->getAsCXXRecordDecl();
        continue;
      }
      Work.push_back(QualType(Held->getBaseElementTypeUnsafe(), 0));
    }
    for (const CXXBaseSpecifier &Base : Record->bases())
      Work.push_back(Base.getType());
  }
  return nullptr;
}

/// Whether \p Type is a class that the collection class \p Collection holds
/// by value, in a member, a member of one, or a base: a part of it.
static bool heldPart(QualType Type, const CXXRecordDecl *Collection) {
  const auto *Target = Type->getAsCXXRecordDecl();
  if (!Target)
    return false;
  llvm::SmallVector<const CXXRecordDecl *, 8> Work{Collection};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const CXXRecordDecl *Record = Work.pop_back_val();
    if (!Record || !Record->hasDefinition() ||
        !Visited.insert(Record->getDefinition()).second)
      continue;
    Record = Record->getDefinition();
    for (const FieldDecl *Member : Record->fields()) {
      const QualType Held = Member->getType();
      if (Held->isReferenceType() || Held->isPointerType())
        continue;
      const auto *Part = Held->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
      if (!Part)
        continue;
      if (Part->getCanonicalDecl() == Target->getCanonicalDecl())
        return true;
      Work.push_back(Part);
    }
    for (const CXXBaseSpecifier &Base : Record->bases())
      if (const CXXRecordDecl *Inherited = Base.getType()->getAsCXXRecordDecl())
        Work.push_back(Inherited);
  }
  return false;
}

bool isRemovingName(const CXXMethodDecl *Method,
                    llvm::ArrayRef<StringRef> RemovingMethods) {
  return Method && Method->getIdentifier() &&
         matchesNamePattern(identifierTextOf(Method), RemovingMethods);
}

bool isLookupOperator(OverloadedOperatorKind Operator) {
  return Operator == OO_Subscript || Operator == OO_Call;
}

const Expr *insertedKeyOf(const CMemberCall &Call, bool bExact) {
  const CXXMethodDecl *Method = Call ? Call->getMethodDecl() : nullptr;
  if (!Method)
    return nullptr;
  const CEntryListing Listing = entryListingOf(Method, bExact);
  return Listing.bAdds && Listing.KeyIndex < Call->getNumArgs()
             ? Call->getArg(Listing.KeyIndex)
             : nullptr;
}

/// Whether \p Operator adds to the left operand: `+=`, `|=`.
static bool isAddingOperator(OverloadedOperatorKind Operator) {
  return Operator == OO_PlusEqual || Operator == OO_PipeEqual;
}

/// Whether \p Operator is a binary one that makes a new value of its
/// operands, `mp_Items - _Other` or `mp_Items == _Other`, rather than changing
/// the left one, like `-=` does, also when its object isn't const, `operator-
/// (this Self &&_Self, ...)` of a `TCSet`.
static bool isValueOperator(OverloadedOperatorKind Operator) {
  switch (Operator) {
  case OO_Plus:
  case OO_Minus:
  case OO_Star:
  case OO_Slash:
  case OO_Percent:
  case OO_Caret:
  case OO_Amp:
  case OO_Pipe:
  case OO_EqualEqual:
  case OO_ExclaimEqual:
  case OO_Less:
  case OO_Greater:
  case OO_LessEqual:
  case OO_GreaterEqual:
  case OO_Spaceship:
  case OO_AmpAmp:
  case OO_PipePipe:
    return true;
  default:
    return false;
  }
}

/// Whether \p Method is a binary value operator (isValueOperator) by its
/// parameters, one besides its object.
static bool isBinaryValueOperator(const CXXMethodDecl *Method) {
  return isValueOperator(Method->getOverloadedOperator()) &&
         Method->getNumParams() ==
             (Method->isExplicitObjectMemberFunction() ? 2u : 1u);
}

/// Of a buffer owner that isn't node-stable (the buffer kinds of OwnerTypes,
/// isBufferOwningType, not of NodeStableContainers): whether \p Method, a
/// member function of it or of a view of it, can move its elements, so that a
/// pointer to one dangles: every non-const one but element access and
/// iteration (`operator[]`, `operator()`, a binary value operator,
/// IteratorMethods, ElementAccessMethods), which grows, shrinks, reorders or
/// reserves it, decided by the name and the kind, whatever its body shows.
static bool movesElements(const CXXMethodDecl *Method, QualType Collection,
                          const CListLists &Lists, const ASTContext &Context) {
  if (hasConstObject(Method) || Method->isStatic() ||
      isa<CXXDestructorDecl>(Method))
    return false;
  if (Collection.isNull() || !Collection->getAsCXXRecordDecl() ||
      !isBufferOwningType(Collection, Context) ||
      matchesTypeName(Collection, Lists.NodeStableContainers, Context))
    return false;
  if (const OverloadedOperatorKind Operator = Method->getOverloadedOperator();
      Operator != OO_None)
    return !isLookupOperator(Operator) && !isBinaryValueOperator(Method);
  return !(Method->getIdentifier() &&
           (matchesNamePattern(identifierTextOf(Method),
                               Lists.IteratorMethods) ||
            matchesNamePattern(identifierTextOf(Method),
                               Lists.ElementAccessMethods)));
}

/// Of a buffer owner, whether \p Method gives access to its elements by
/// name (ElementAccessMethods).
static bool isElementAccess(const CXXMethodDecl *Method, QualType Collection,
                            const CListLists &Lists,
                            const ASTContext &Context) {
  return !Collection.isNull() && Method->getIdentifier() &&
         isBufferOwningType(Collection, Context) &&
         matchesNamePattern(identifierTextOf(Method),
                            Lists.ElementAccessMethods);
}

/// Whether \p Call is given a callable by an argument: a function, a pointer
/// to one or to a member function, a lambda, a class with a call operator.
static bool givenCallable(const CMemberCall &Call) {
  return Call && llvm::any_of(Call->arguments(), [](const Expr *Argument) {
           const QualType Type = Argument->getType().getNonReferenceType();
           if (Type->isFunctionPointerType() || Type->isFunctionType() ||
               Type->isMemberFunctionPointerType())
             return true;
           const CXXRecordDecl *Record = Type->getAsCXXRecordDecl();
           return Record && Record->hasDefinition() &&
                  (Record->isLambda() ||
                   llvm::any_of(Record->getDefinition()->methods(),
                                [](const CXXMethodDecl *Each) {
                                  return Each->getOverloadedOperator() ==
                                         OO_Call;
                                }));
         });
}

/// Whether \p Method is the member function \p Entry of a list names,
/// `Class::Name[/Arity]`: of a class template's specialization by its
/// template's member, its class by its qualified name (hasQualifiedName), the
/// function by its name or, of an operator, its spelling (`operator[]`,
/// `operator()`); every overload of that name, or with `/Arity` only those
/// DECLARED with that many parameters before a parameter pack that ends them
/// (`try_emplace(Key, Args...)` has 1, `try_emplace(Hint, Key, Args...)` 2).
static bool namesMemberFunction(const FunctionDecl *Method, StringRef Entry) {
  const auto *Member = dyn_cast_or_null<CXXMethodDecl>(Method);
  if (!Member)
    return false;
  // A member of a class template's specialization by its template's name.
  const CXXMethodDecl *Named = Member;
  if (const auto *Pattern = dyn_cast_or_null<CXXMethodDecl>(
          Member->getTemplateInstantiationPattern()))
    Named = Pattern;
  if (const auto [Written, Arity] = Entry.trim().rsplit('/');
      !Arity.empty() && llvm::all_of(Arity, llvm::isDigit)) {
    unsigned Count = 0, Declared = Named->getNumParams();
    if (Declared && Named->getParamDecl(Declared - 1)->isParameterPack())
      --Declared;
    if (Arity.getAsInteger(10, Count) || Declared != Count)
      return false;
    Entry = Written;
  }
  const auto [Class, Name] = Entry.trim().rsplit("::");
  if (Name.empty())
    return false;
  if (Named->getIdentifier()) {
    if (identifierTextOf(Named) != Name)
      return false;
  } else if (StringRef Spelled = Name;
             Named->getOverloadedOperator() == OO_None ||
             !Spelled.consume_front("operator") ||
             Spelled.trim() !=
                 getOperatorSpelling(Named->getOverloadedOperator()))
    return false;
  return hasQualifiedName(Named->getParent(), Class);
}

namespace {
/// The entries of one of the lists by the name of the function that each can name
/// (namesMemberFunction), in the list's order.
///
/// An index, not an answer: whether an entry names a function is still asked of each
/// that is found. Built when the list is first asked for. The lists are read before the
/// checks run, and nothing changes them after that.
class CEntriesByName {
public:
  explicit CEntriesByName(ArrayRef<StringRef> Entries) {
    for (StringRef Entry : Entries) {
      // `Class::Name[/Arity][=...]`: more than one arity names nothing, which the
      // question itself says.
      StringRef Name = Entry.split('=').first.trim();
      while (true) {
        const auto [Written, Arity] = Name.rsplit('/');
        if (Arity.empty() || !llvm::all_of(Arity, llvm::isDigit))
          break;
        Name = Written.trim();
      }
      const auto [Class, Last] = Name.rsplit("::");
      if (!Last.empty())
        Of[keyOf(Last)].push_back(Entry);
    }
  }

  /// Those that can name \p Method.
  ArrayRef<StringRef> of(const FunctionDecl *Method) const {
    const auto *Named = dyn_cast_or_null<CXXMethodDecl>(Method);
    if (!Named)
      return {};
    if (const auto *Pattern = dyn_cast_or_null<CXXMethodDecl>(
            Named->getTemplateInstantiationPattern()))
      Named = Pattern;
    std::string Key;
    if (Named->getIdentifier())
      Key = keyOf(identifierTextOf(Named));
    else if (Named->getOverloadedOperator() != OO_None)
      Key = "operator" +
            std::string(getOperatorSpelling(Named->getOverloadedOperator()));
    const auto It = Of.find(Key);
    return It == Of.end() ? ArrayRef<StringRef>() : ArrayRef<StringRef>(It->second);
  }

private:
  /// (`operator []` is `operator[]`.)
  static std::string keyOf(StringRef Name) {
    Name = Name.trim();
    if (Name.consume_front("operator"))
      return ("operator" + Name.trim()).str();
    return Name.str();
  }

  llvm::StringMap<llvm::SmallVector<StringRef, 2>> Of;
};
} // namespace

/// The parameter of \p Method that EntryUnlinkingMethods says is given the
/// entry it unlinks from whatever list holds it (`Class::Name=Index,kind`),
/// of the entry's kind: a pointer, or a non-const lvalue reference; none of a
/// function of none, or of an overload whose parameter is of another kind,
/// `f_InsertAfter(t_CData const &, ...)`, which copies.
namespace {
/// Of each member function asked, what the lists say of it (entryListingOf,
/// unlinkedParameterOf), read once while the lists (the vocabulary) are the
/// same.
struct CListingsAsked {
  llvm::DenseMap<std::pair<const FunctionDecl *, unsigned>, CEntryListing> Entries;
  llvm::DenseMap<const CXXMethodDecl *, const ParmVarDecl *> Unlinked;
  std::optional<CEntriesByName> Unlinking, Giving, Adding;
};

/// \p Index, one of the above, of the list \p Entries.
const CEntriesByName &entriesByName(std::optional<CEntriesByName> &Index,
                                    ArrayRef<StringRef> Entries) {
  if (!Index)
    Index.emplace(Entries);
  return *Index;
}
/// Of each vocabulary (each check's: the checks run in turn), its answers
/// (kept, not cleared when another check's is current).
struct CListingsByVocabulary {
  llvm::DenseMap<const CVocabulary *, CListingsAsked> Of;
};
} // namespace

static CListingsAsked &listingsAsked(const ASTContext &Context) {
  return astCache<CListingsByVocabulary>(Context).Of[&vocabulary()];
}

static const ParmVarDecl *unlinkedParameterOfUncached(const CXXMethodDecl *Method);

const ParmVarDecl *unlinkedParameterOf(const CXXMethodDecl *Method) {
  if (!Method || !Method->getIdentifier())
    return nullptr;
  auto &Cache = listingsAsked(Method->getASTContext()).Unlinked;
  if (const auto It = Cache.find(Method); It != Cache.end())
    return It->second;
  const ParmVarDecl *Parameter = unlinkedParameterOfUncached(Method);
  Cache[Method] = Parameter;
  return Parameter;
}

static const ParmVarDecl *unlinkedParameterOfUncached(const CXXMethodDecl *Method) {
  for (StringRef Entry :
       entriesByName(listingsAsked(Method->getASTContext()).Unlinking,
                     vocabulary().EntryUnlinkingMethods.names())
           .of(Method)) {
    const auto [Name, Rest] = Entry.split('=');
    const auto [IndexText, Kind] = Rest.split(',');
    unsigned Index = 0;
    if (IndexText.trim().getAsInteger(10, Index) ||
        Index >= Method->getNumParams() || !namesMemberFunction(Method, Name))
      continue;
    const ParmVarDecl *Parameter = Method->getParamDecl(Index);
    const QualType Type = Parameter->getType();
    if (Kind.trim() == "pointer" ? Type->isPointerType()
        : Kind.trim() == "reference"
            ? Type->isLValueReferenceType() &&
                  !Type.getNonReferenceType().isConstQualified()
            : false)
      return Parameter;
  }
  return nullptr;
}

static CEntryListing entryListingOfUncached(const FunctionDecl *Method,
                                            bool bExact);

CEntryListing entryListingOf(const FunctionDecl *Method, bool bExact) {
  if (!Method)
    return CEntryListing();
  auto &Cache = listingsAsked(Method->getASTContext()).Entries;
  const auto Key = std::make_pair(Method, static_cast<unsigned>(bExact));
  if (const auto It = Cache.find(Key); It != Cache.end())
    return It->second;
  const CEntryListing Listing = entryListingOfUncached(Method, bExact);
  Cache[Key] = Listing;
  return Listing;
}

static CEntryListing entryListingOfUncached(const FunctionDecl *Method,
                                            bool bExact) {
  CEntryListing Listing;
  // (Not exact, the insertion search's: every overload of a name, the first
  // entry naming it.)
  auto Names = [&](StringRef Entry) {
    if (!bExact)
      if (const auto [Written, Arity] = Entry.trim().rsplit('/');
          !Arity.empty() && llvm::all_of(Arity, llvm::isDigit))
        Entry = Written;
    return namesMemberFunction(Method, Entry);
  };
  // (Of several entries naming it, the most specific decides: one with an
  // arity over one without, then the longer qualified name; of equally
  // specific ones that disagree, a configuration error (MalterlibCheck), the
  // reporting side here: a key, and an adding function's `none`.)
  auto Specificity = [](StringRef Name) {
    // (A leading `::` qualifies nothing more.)
    Name = Name.trim();
    Name.consume_front("::");
    const auto [Written, Arity] = Name.rsplit('/');
    const bool bArity = !Arity.empty() && llvm::all_of(Arity, llvm::isDigit);
    return std::make_pair(bArity ? 1 : 0,
                          static_cast<int>((bArity ? Written : Name)
                                               .count("::")));
  };
  std::optional<std::pair<int, int>> Best;
  CListingsAsked &Asked = listingsAsked(Method->getASTContext());
  for (StringRef Entry :
       entriesByName(Asked.Giving, vocabulary().EntryGivingMethods.names())
           .of(Method)) {
    const auto [Name, Kind] = Entry.split('=');
    if (!Names(Name))
      continue;
    const auto Of = Specificity(Name);
    if (!Best || Of > *Best) {
      Best = Of;
      Listing.bGivesEntry = true;
      Listing.bGivesKey = Kind.trim() == "key";
    } else if (Of == *Best)
      Listing.bGivesKey |= Kind.trim() == "key";
  }
  // (A const member function never adds, whatever list names it: a const
  // `operator[]` is a lookup, an entry only by EntryGivingMethods.)
  if (const auto *Member = dyn_cast<CXXMethodDecl>(Method);
      bExact && Member && Member->isConst())
    return Listing;
  std::optional<std::pair<int, int>> BestAdding;
  bool bAddsEntry = false;
  for (StringRef Entry :
       entriesByName(Asked.Adding, vocabulary().EntryAddingMethods.names())
           .of(Method)) {
    const auto [Name, Rest] = Entry.split('=');
    if (!Names(Name))
      continue;
    const auto [Kind, IndexText] = Rest.split(',');
    const auto Of = Specificity(Name);
    if (BestAdding && Of < *BestAdding)
      continue;
    if (!BestAdding || Of > *BestAdding) {
      bAddsEntry = Kind.trim() == "entry";
      Listing.KeyIndex = CEntryListing().KeyIndex;
      if (!IndexText.trim().empty())
        IndexText.trim().getAsInteger(10, Listing.KeyIndex);
    } else
      bAddsEntry &= Kind.trim() == "entry";
    BestAdding = Of;
    Listing.bAdds = true;
  }
  Listing.bGivesEntry |= bAddsEntry;
  return Listing;
}

/// What the result of \p Method gives of the collection class
/// \p Collection: itself, a view of it, what isn't followed, or none
/// (Harmless, decided by the rows after it).
static std::optional<EListEffect>
resultEffectOf(const FunctionDecl *Method, const CXXRecordDecl *Collection) {
  const QualType Result = Method->getReturnType();
  if (Result->isDependentType() || Result->isUndeducedType())
    return EListEffect::GivesUnfollowed;
  if (changeableCollection(Result, Collection))
    return EListEffect::IsCollection;
  // A pointer to a view, or a reference or pointer through which a part of
  // it can be changed, a member it holds by value (heldPart).
  if ((Result->isPointerType() &&
       viewOf(Result->getPointeeType(), Collection)) ||
      ((Result->isPointerType() || Result->isReferenceType()) &&
       !Result->getPointeeType().isConstQualified() &&
       heldPart(Result->getPointeeType(), Collection)))
    return EListEffect::GivesUnfollowed;
  if (Result->isPointerType())
    return std::nullopt;
  if (viewOf(Result, Collection))
    return EListEffect::MakesView;
  return std::nullopt;
}



bool givesEntry(const CListEffect &Effect) {
  // An iterator refers to an element, and so does a buffer owner's element
  // access; of a lookup, a const function or a harmless one, what the entry
  // lists say (any other reference or pointer it gives is
  // a view of its representation, the solver's row; through const, a read).
  if (Effect.Effect == EListEffect::MakesIterator ||
      Effect.Effect == EListEffect::ElementAccess)
    return true;
  return listsDecideEntry(Effect.Effect) && Effect.bListedEntry;
}

/// The rows of a member function of the collection or of a view of it that
/// the operator kinds and the destructor don't decide: removing by name
/// (also, of a view, by its body), iterator-making, by its result, virtual,
/// given a callable, of what isn't listed, element access, or harmless.
static CListEffect namedEffectOf(const CXXMethodDecl *Method,
                                 const CListUse &Use, const CListLists &Lists,
                                 const ASTContext &Context) {
  const bool OnView = Use.Receiver == EListReceiver::View;
  if (isRemovingName(Method, Lists.RemovingMethods) ||
      (OnView && Method->getIdentifier() && !Use.bByDeclaration &&
       callsOwnMethod(Method, Lists.RemovingMethods)))
    return {EListEffect::Removes};
  if (Method->getIdentifier() &&
      matchesNamePattern(identifierTextOf(Method), Lists.IteratorMethods))
    return {EListEffect::MakesIterator};
  // The class whose object the function is called on (a view's class) or a
  // class the collection derives from, which the collection is.
  const CXXRecordDecl *Collection =
      Use.Collection.isNull() ? nullptr : Use.Collection->getAsCXXRecordDecl();
  if (!Collection)
    return {EListEffect::Harmless};
  // Of a view, ending it doesn't change the collection.
  if (OnView && isa<CXXDestructorDecl>(Method))
    return {EListEffect::Harmless};
  if (const std::optional<EListEffect> Result =
          resultEffectOf(Method, Collection))
    return {*Result};
  if (Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
      !Method->getParent()->hasAttr<FinalAttr>())
    return {EListEffect::Virtual};
  if (givenCallable(Use.Call))
    return {EListEffect::GivenCallable};
  if (isElementAccess(Method, Use.Collection, Lists, Context))
    return {EListEffect::ElementAccess};
  return {EListEffect::Harmless};
}

/// Of the object of a call on the collection itself.
static CListEffect objectEffectOf(const CXXMethodDecl *Method,
                                  const CListUse &Use, const CListLists &Lists,
                                  const ASTContext &Context) {
  if (consumesObject(Use.Call))
    return {EListEffect::Consumes};
  if (hasConstObject(Method))
    return {EListEffect::ConstObject};
  if (movesElements(Method, Use.Collection, Lists, Context))
    return {EListEffect::MovesElements};
  // Assigning, like `mp_Items = {}` or `mp_Items.operator=({})`, replaces its
  // entries, and so can another operator that isn't const, `operator-=`, but
  // the lookups, the additions and the value operators don't.
  if (const OverloadedOperatorKind Operator = Method->getOverloadedOperator();
      Operator != OO_None) {
    if (isLookupOperator(Operator))
      return {EListEffect::Lookup};
    if (isAddingOperator(Operator))
      return {EListEffect::Adds};
    if (isBinaryValueOperator(Method))
      return {EListEffect::MakesValue};
    return {EListEffect::Removes};
  }
  // Destroying it, `mp_Items.~TCMap()`, removes its entries.
  if (isa<CXXDestructorDecl>(Method))
    return {EListEffect::Removes};
  // Also one whose body calls one of its object that removes, `f_GetArray(
  // _Len)` of `f_SetLen(_Len); return f_GetArray();`, also deeper, and one
  // RemovingMethods names: given the key it removes by.
  if (Method->getIdentifier() && !Use.bByDeclaration &&
      callsOwnMethod(Method, Lists.RemovingMethods)) {
    CListEffect Effect{EListEffect::Removes};
    if (Use.Call && Use.Call->getNumArgs() > 0)
      Effect.Key = Use.Call->getArg(0);
    return Effect;
  }
  return namedEffectOf(Method, Use, Lists, Context);
}

/// Of the object of a call on a view of the collection.
static CListEffect viewEffectOf(const CXXMethodDecl *Method,
                                const CListUse &Use, const CListLists &Lists,
                                const ASTContext &Context) {
  if (movesElements(Method, Use.Collection, Lists, Context))
    return {EListEffect::MovesElements};
  return namedEffectOf(Method, Use, Lists, Context);
}

/// Of the object of a call on an iterator of the collection: removing by
/// name, another iterator of the same class (by value), else harmless.
static CListEffect iteratorEffectOf(const CXXMethodDecl *Method,
                                    const CListUse &Use,
                                    const CListLists &Lists) {
  if (isRemovingName(Method, Lists.RemovingMethods))
    return {EListEffect::Removes};
  if (Use.Call && Use.IteratorClass &&
      !Method->getReturnType()->isReferenceType())
    if (const CXXRecordDecl *Result =
            Method->getReturnType()->getAsCXXRecordDecl();
        Result && Result->getCanonicalDecl() ==
                      Use.IteratorClass->getCanonicalDecl())
      return {EListEffect::MakesIterator};
  return {EListEffect::Harmless};
}

/// Of an argument: an entry unlinked, a fresh key made of it (FreshKeyFunctions,
/// which only reads it), an iterator made of it by a free `begin(Container)`,
/// a listed container's copy, else of no list (decided by the parameter's
/// declaration where it is given).
static CListEffect argumentEffectOf(const CListUse &Use,
                                    const CListLists &Lists,
                                    const ASTContext &Context) {
  const FunctionDecl *Callee = Use.Callee;
  if (const ParmVarDecl *Parameter =
          unlinkedParameterOf(dyn_cast_or_null<CXXMethodDecl>(Callee));
      Parameter && Parameter->getFunctionScopeIndex() == Use.iParameter)
    return {EListEffect::UnlinksEntry, Parameter};
  if (Callee && Callee->getIdentifier() &&
      matchesNamePattern(identifierTextOf(Callee), Lists.FreshKeyFunctions))
    return {EListEffect::Lookup};
  if (Callee && Callee->getIdentifier() &&
      matchesNamePattern(identifierTextOf(Callee), Lists.IteratorMethods))
    return {EListEffect::MakesIterator};
  // A constructor or an assignment of a listed container (isListedContainer),
  // of the same template or another, given it as an lvalue for an lvalue
  // reference, `auto Copy = mp_Items;`, `Out = mp_Items;`, a parameter by
  // value (overload resolution picks the template taking a non-const
  // reference, `TCMap(TCMap<...> &)`, for a non-const lvalue): a copy, which
  // doesn't change its source. As an rvalue it is moved from.
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  const QualType Type = Callee && Use.iParameter < Callee->getNumParams()
                            ? Callee->getParamDecl(Use.iParameter)->getType()
                            : QualType();
  if (Method && !Type.isNull() && Type->isLValueReferenceType() && Use.Given &&
      Use.Given->isLValue() &&
      (isa<CXXConstructorDecl>(Method) ||
       Method->getOverloadedOperator() == OO_Equal) &&
      isListedContainer(Context.getCanonicalTagType(Method->getParent()),
                        Context))
    return {EListEffect::Copies};
  return {EListEffect::NotListed};
}

CListEffect listEffectOf(const CListUse &Use, const CListLists &Lists,
                         const ASTContext &Context) {
  switch (Use.Operand) {
  case EListOperand::Argument:
    return argumentEffectOf(Use, Lists, Context);
  case EListOperand::Object:
    break;
  }
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Use.Callee);
  if (!Method)
    return {EListEffect::NotListed};
  switch (Use.Receiver) {
  case EListReceiver::Collection: {
    CListEffect Effect = objectEffectOf(Method, Use, Lists, Context);
    // What the lists say of its result (givesEntry), also where an earlier
    // row decides its effect (a const object): the entry lists, an iterator
    // (IteratorMethods), or of a buffer owner its element access (its names,
    // ElementAccessMethods, and by kind `operator[]`, `operator()`).
    // (An entry's key, `f_FindSmallestKey`, is no entry here: what it gives
    // through a non-const pointer or reference is a view of the collection's
    // representation, through a const one a read.)
    const CEntryListing Listing = entryListingOf(Method);
    Effect.bListedEntry =
        (Listing.bGivesEntry && !Listing.bGivesKey) ||
        (Method->getIdentifier() &&
         matchesNamePattern(identifierTextOf(Method), Lists.IteratorMethods)) ||
        isElementAccess(Method, Use.Collection, Lists, Context) ||
        (isLookupOperator(Method->getOverloadedOperator()) &&
         !Use.Collection.isNull() &&
         isBufferOwningType(Use.Collection, Context));
    return Effect;
  }
  case EListReceiver::View:
    return viewEffectOf(Method, Use, Lists, Context);
  case EListReceiver::Iterator:
    return iteratorEffectOf(Method, Use, Lists);
  }
  llvm_unreachable("every receiver is decided above");
}

EPlacement placementOfCallee(const FunctionDecl *Callee) {
  if (!Callee || !Callee->getIdentifier())
    return EPlacement::None;
  // (The name's last part first, the one every entry has: most calls end
  // here, before a qualified name is printed.)
  if (!llvm::is_contained(
          {StringRef("destroy_at"), StringRef("construct_at"),
           StringRef("memset"), StringRef("memcpy"), StringRef("memmove"),
           StringRef("bzero"), StringRef("__builtin_memset"),
           StringRef("__builtin_memcpy"), StringRef("__builtin_memmove"),
           StringRef("fg_MemClear"), StringRef("fg_MemCopy"),
           StringRef("fg_MemMove")},
          Callee->getName()))
    return EPlacement::None;
  if (isNamedAs(Callee, "::std::destroy_at") ||
      isNamedAs(Callee, "::std::construct_at"))
    return EPlacement::Ends;
  const std::string Name = Callee->getQualifiedNameAsString();
  if (llvm::is_contained({StringRef("memset"), StringRef("memcpy"),
                          StringRef("memmove"), StringRef("bzero"),
                          StringRef("__builtin_memset"),
                          StringRef("__builtin_memcpy"),
                          StringRef("__builtin_memmove")},
                         StringRef(Name)) ||
      llvm::is_contained({StringRef("fg_MemClear"), StringRef("fg_MemCopy"),
                          StringRef("fg_MemMove")},
                         Callee->getName()))
    return EPlacement::Writes;
  return EPlacement::None;
}

bool listedMoveOrForward(const FunctionDecl *Callee) {
  return Callee && llvm::any_of(vocabulary().MoveOrForwardFunctions.names(),
                                [&](StringRef Entry) {
                                  return isNamedAs(Callee, Entry);
                                });
}

bool listedScopeExit(const FunctionDecl *Maker) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Maker);
  if (!Maker || (Method && Method->getOverloadedOperator() != OO_Slash))
    return false;
  const NamedDecl *Named = Maker;
  if (Method)
    Named = Method->getParent();
  return llvm::any_of(vocabulary().ScopeExitHelpers.names(),
                      [&](StringRef Entry) {
                        return Entry.starts_with("::") &&
                               isNamedAs(Named, Entry);
                      });
}

/// Whether an entry of InPlaceCallees names \p Callee: once per function and
/// vocabulary, as nearly none is.
static bool namedInPlaceCallee(const FunctionDecl *Callee) {
  struct CNamed {
    const CVocabulary *Vocabulary = nullptr;
    llvm::DenseMap<const FunctionDecl *, bool> Of;
  };
  CNamed &Named = astCache<CNamed>(Callee->getASTContext());
  if (Named.Vocabulary != &vocabulary()) {
    Named.Vocabulary = &vocabulary();
    Named.Of.clear();
  }
  if (const auto It = Named.Of.find(Callee); It != Named.Of.end())
    return It->second;
  const bool bNamed =
      llvm::any_of(vocabulary().InPlaceCallees.names(), [&](StringRef Entry) {
        return isNamedAs(Callee, Entry.split('=').first.trim());
      });
  // (Not what is told once the root's work is spent.)
  if (!workSpent())
    Named.Of[Callee] = bNamed;
  return bNamed;
}

bool listedInPlaceCallee(const FunctionDecl *Callee, unsigned iParameter) {
  if (!Callee || !namedInPlaceCallee(Callee))
    return false;
  for (StringRef Entry : vocabulary().InPlaceCallees.names()) {
    const auto [Name, Indexes] = Entry.split('=');
    if (!isNamedAs(Callee, Name.trim()))
      continue;
    if (Indexes.empty())
      return iParameter == 0;
    llvm::SmallVector<StringRef, 4> Parts;
    Indexes.split(Parts, ',');
    for (StringRef Part : Parts) {
      unsigned Number = 0;
      if (!Part.trim().getAsInteger(10, Number) && Number == iParameter)
        return true;
    }
  }
  return false;
}

bool givesBackGiven(const FunctionDecl *Callee) {
  if (!Callee)
    return false;
  // (Each entry as written: a qualified one names that function, a bare one,
  // of a configuration, any of its name: its trust.)
  if (listedMoveOrForward(Callee))
    return true;
  if (const CLibraryFunction *Library = libraryFunction(Callee);
      Library && Library->Returns == 0 && !Library->New &&
      Library->Arguments[0] == EArgumentUse::None)
    return true;
  return isNamedAs(Callee, "::std::launder") ||
         isNamedAs(Callee, "::std::to_address") ||
         isNamedAs(Callee, "::std::assume_aligned");
}

/// Whether \p Method is an owner's access by its name, never by its
/// declaration alone: `operator*` and
/// `operator->` of every owner, and the functions OwnerAccessMethods names
/// (`f_Get`); another const function giving a pointer to the owned type,
/// `f_GetFallback()`, may give another object. Const, of an implicit object,
/// taking nothing, giving a reference or a pointer.
static bool namedOwnerAccess(const CXXMethodDecl *Method) {
  if (!Method || !Method->isConst() ||
      !Method->isImplicitObjectMemberFunction() || Method->getNumParams() != 0)
    return false;
  if (Method->getOverloadedOperator() != OO_Star &&
      Method->getOverloadedOperator() != OO_Arrow &&
      llvm::none_of(vocabulary().OwnerAccessMethods.names(),
                    [&](StringRef Entry) {
                      return namesMemberFunction(Method, Entry);
                    }))
    return false;
  // (Not one that can give an object with static storage instead of what it
  // owns.)
  if (returnsPartOrStatic(Method))
    return false;
  const QualType Result = Method->getReturnType();
  return Result->isReferenceType() || Result->isPointerType();
}

bool referringOwner(const CXXRecordDecl *Record, QualType *Referred) {
  if (Referred)
    *Referred = QualType();
  if (!Record)
    return false;
  const ASTContext &Context = Record->getASTContext();
  const QualType Type = Context.getCanonicalTagType(Record);
  const EOwnerKind Kind = ownerKindOf(Type, Context);
  if (Kind != EOwnerKind::Shared && Kind != EOwnerKind::Weak &&
      !matchesTypeName(Type, vocabulary().PointerOwnerTypes.names(), Context))
    return false;
  if (Referred)
    if (const auto *Specialization =
            dyn_cast<ClassTemplateSpecializationDecl>(Record))
      for (const TemplateArgument &Argument :
           Specialization->getTemplateArgs().asArray())
        if (Argument.getKind() == TemplateArgument::Type) {
          *Referred = Argument.getAsType();
          break;
        }
  return true;
}

bool referringWithoutOwning(const CXXRecordDecl *Record) {
  if (!Record)
    return false;
  const ASTContext &Context = Record->getASTContext();
  const QualType Type = Context.getCanonicalTagType(Record);
  return ownerKindOf(Type, Context) == EOwnerKind::Weak ||
         matchesTypeName(Type, vocabulary().PointerOwnerTypes.names(), Context);
}

QualType referredAccessOf(const FunctionDecl *Callee) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  if (!namedOwnerAccess(Method) ||
      !matchesTypeName(
          Method->getASTContext().getCanonicalTagType(Method->getParent()),
          vocabulary().PointerOwnerTypes.names(), Method->getASTContext()))
    return {};
  return Method->getReturnType()->getPointeeType();
}

QualType ownerAccessOf(const FunctionDecl *Callee) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  if (!namedOwnerAccess(Method))
    return {};
  const QualType Result = Method->getReturnType();
  const QualType Owned = ownedType(Method->getParent());
  if (Owned.isNull() ||
      Owned.getCanonicalType().getUnqualifiedType() !=
          Result->getPointeeType().getCanonicalType().getUnqualifiedType())
    return {};
  return Owned;
}

QualType ownedType(const CXXRecordDecl *Record) {
  const ASTContext &Context = Record->getASTContext();
  const QualType Type = Context.getCanonicalTagType(Record);
  const EOwnerKind Kind = ownerKindOf(Type, Context);
  if (Kind != EOwnerKind::Shared && Kind != EOwnerKind::Unique)
    return {};
  return ownedPointee(Type);
}

/// The member of the class template's pattern (or of the member class's) a
/// data member of an instantiation is (\p Field itself if none): code written
/// in the template that isn't instantiated (a default member initializer no
/// constructor used) names that one.
static const FieldDecl *fieldPattern(const FieldDecl *Field) {
  const auto *Class = dyn_cast<CXXRecordDecl>(Field->getParent());
  const CXXRecordDecl *Pattern =
      Class ? Class->getTemplateInstantiationPattern() : nullptr;
  if (Pattern && Pattern != Class)
    for (const FieldDecl *Each : Pattern->fields())
      if (Each->getFieldIndex() == Field->getFieldIndex())
        return Each->getCanonicalDecl();
  return Field->getCanonicalDecl();
}

namespace {
/// The data members whose address the translation unit takes other than for
/// a direct load or store (memberAddressTaken), each as its template's
/// (fieldPattern).
struct CAddressTaken {
  bool bMade = false;
  llvm::DenseSet<const FieldDecl *> Fields;
};

class CAddressTakenFinder : public TCVisitOnce<CAddressTakenFinder> {
public:
  explicit CAddressTakenFinder(llvm::DenseSet<const FieldDecl *> &Fields)
      : Fields(Fields) {}
  bool shouldVisitTemplateInstantiations() const { return true; }
  bool shouldVisitImplicitCode() const { return true; }
  bool shouldVisitLambdaBody() const { return true; }
  /// Each statement once: one a parent shares with another (a `co_await`'s
  /// operand is also its awaiter's) is visited where first met; its own
  /// parents are each visited, which decide.
  bool dataTraverseStmtPre(Stmt *S) { return Seen.insert(S).second; }
  llvm::DenseSet<const Stmt *> Seen;

  /// \p E through what keeps it the same glvalue: parentheses and the
  /// implicit conversions to the same object (no-op, to a base or a derived
  /// class).
  static const Expr *same(const Expr *E) {
    while (E) {
      E = E->IgnoreParens();
      const auto *Cast = dyn_cast<ImplicitCastExpr>(E);
      if (!Cast || !Cast->isGLValue() ||
          (Cast->getCastKind() != CK_NoOp &&
           Cast->getCastKind() != CK_DerivedToBase &&
           Cast->getCastKind() != CK_UncheckedDerivedToBase &&
           Cast->getCastKind() != CK_BaseToDerived))
        return E;
      E = Cast->getSubExpr();
    }
    return E;
  }
  /// The data member \p E names (a member access or, forming a pointer to
  /// it, its qualified name), through same().
  static const FieldDecl *named(const Expr *E) {
    E = same(E);
    if (const auto *Member = dyn_cast_or_null<MemberExpr>(E))
      return dyn_cast<FieldDecl>(Member->getMemberDecl());
    if (const auto *Reference = dyn_cast_or_null<DeclRefExpr>(E))
      return dyn_cast<FieldDecl>(Reference->getDecl());
    return nullptr;
  }
  void taken(const Expr *E) {
    if (const FieldDecl *Field = named(E))
      Fields.insert(fieldPattern(Field));
  }
  /// Whether \p Parent uses its operand \p Child (a member named) only as
  /// what the IR loads, stores or calls a member function on in place: THE
  /// CLOSED LIST of uses that don't take the member's address; every other
  /// use takes it (a reference
  /// binding, `&`, a structured binding, a pointer to a member formed, an
  /// argument for a reference parameter, a returned glvalue, ...).
  static bool inPlace(const Stmt *Parent, const Expr *Child) {
    if (const auto *Cast = dyn_cast<CastExpr>(Parent))
      return Cast->getCastKind() == CK_LValueToRValue ||
             Cast->getCastKind() == CK_ToVoid;
    if (const auto *Binary = dyn_cast<BinaryOperator>(Parent))
      return (Binary->isAssignmentOp() || Binary->getOpcode() == BO_Comma) &&
             same(Binary->getLHS()) == Child;
    if (const auto *Unary = dyn_cast<UnaryOperator>(Parent))
      return Unary->isIncrementDecrementOp();
    if (const auto *Member = dyn_cast<MemberExpr>(Parent))
      return !Member->isArrow() && same(Member->getBase()) == Child;
    if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Parent))
      if (const auto *Method =
              dyn_cast_or_null<CXXMethodDecl>(Operator->getDirectCallee());
          Method && Method->isImplicitObjectMemberFunction() &&
          Operator->getNumArgs() && same(Operator->getArg(0)) == Child)
        return true;
    return false;
  }
  bool VisitStmt(Stmt *Parent) {
    // (Through what keeps the same glvalue: its own parent decides.)
    if (const auto *E = dyn_cast<Expr>(Parent); E && same(E) != E)
      return true;
    for (const Stmt *Each : Parent->children()) {
      const auto *Child = dyn_cast_or_null<Expr>(Each);
      if (!Child || !named(Child))
        continue;
      if (!inPlace(Parent, same(Child)))
        taken(Child);
    }
    return true;
  }
  // What has no statement for a parent: a reference variable's or
  // init-capture's initializer, a reference member's initializer (in a
  // constructor or by default), a structured binding.
  bool VisitVarDecl(VarDecl *Variable) {
    if (Variable->getType()->isReferenceType() ||
        isa<DecompositionDecl>(Variable))
      taken(Variable->getInit());
    return true;
  }
  bool VisitBindingDecl(BindingDecl *Binding) {
    taken(Binding->getBinding());
    return true;
  }
  bool VisitFieldDecl(FieldDecl *Field) {
    if (Field->getType()->isReferenceType())
      taken(Field->getInClassInitializer());
    return true;
  }
  bool VisitCXXConstructorDecl(CXXConstructorDecl *Constructor) {
    for (const CXXCtorInitializer *Init : Constructor->inits())
      if (const FieldDecl *Member = Init->getMember();
          Member && Member->getType()->isReferenceType())
        taken(Init->getInit());
    return true;
  }

private:
  llvm::DenseSet<const FieldDecl *> &Fields;
};
} // namespace

bool memberAddressTaken(const FieldDecl *Field) {
  if (!Field)
    return false;
  ASTContext &Context = Field->getASTContext();
  CAddressTaken &Taken = astCache<CAddressTaken>(Context);
  if (!Taken.bMade) {
    Taken.bMade = true;
    noteWholeUnitWalk(Context, "member addresses");
    CAddressTakenFinder(Taken.Fields).TraverseDecl(
        Context.getTranslationUnitDecl());
  }
  return Taken.Fields.contains(fieldPattern(Field));
}

namespace {
/// The stores into a data member of a body and of what it calls
/// (writesField).
class CFieldWriteFinder : public RecursiveASTVisitor<CFieldWriteFinder> {
public:
  CFieldWriteFinder(const FieldDecl *Field,
                    llvm::SmallPtrSetImpl<const FunctionDecl *> &Seen)
      : Field(Field), Seen(Seen) {}
  bool shouldVisitTemplateInstantiations() const { return true; }
  bool shouldVisitLambdaBody() const { return true; }
  bool bWrites = false;
  bool names(const Expr *E) const {
    if (const auto *Member = dyn_cast_or_null<MemberExpr>(
            E ? E->IgnoreParenImpCasts() : nullptr))
      if (const auto *Named = dyn_cast<FieldDecl>(Member->getMemberDecl()))
        return Named->getCanonicalDecl() == Field;
    return false;
  }
  bool VisitBinaryOperator(BinaryOperator *Binary) {
    if (Binary->isAssignmentOp() && names(Binary->getLHS()))
      bWrites = true;
    return !bWrites;
  }
  bool VisitUnaryOperator(UnaryOperator *Unary) {
    if (Unary->isIncrementDecrementOp() && names(Unary->getSubExpr()))
      bWrites = true;
    return !bWrites;
  }
  bool VisitCallExpr(CallExpr *Call) {
    if (const FunctionDecl *Callee = Call->getDirectCallee())
      if (const FunctionDecl *Defined = Callee->getDefinition();
          Defined && Seen.size() < 64 && Seen.insert(Defined).second &&
          Defined->getBody())
        TraverseStmt(Defined->getBody());
    return !bWrites;
  }
  bool VisitCXXConstructExpr(CXXConstructExpr *Construct) {
    if (const CXXConstructorDecl *Constructor = Construct->getConstructor())
      if (const FunctionDecl *Defined = Constructor->getDefinition();
          Defined && Seen.size() < 64 && Seen.insert(Defined).second)
        TraverseDecl(const_cast<FunctionDecl *>(Defined));
    return !bWrites;
  }

private:
  const FieldDecl *Field;
  llvm::SmallPtrSetImpl<const FunctionDecl *> &Seen;
};
} // namespace

bool writesField(const FunctionDecl *Function, const FieldDecl *Field) {
  if (!Function || !Field)
    return false;
  const FunctionDecl *Defined = Function->getDefinition();
  if (!Defined)
    return false;
  llvm::SmallPtrSet<const FunctionDecl *, 16> Seen{Defined};
  CFieldWriteFinder Finder(Field->getCanonicalDecl(), Seen);
  Finder.TraverseDecl(const_cast<FunctionDecl *>(Defined));
  return Finder.bWrites;
}

bool mayHoldAddressOf(QualType Type, QualType Pointee) {
  if (Type.isNull() || Pointee.isNull())
    return true;
  const clang::Type *Target =
      Pointee.getCanonicalType().getUnqualifiedType().getTypePtr();
  llvm::SmallVector<QualType, 8> Work{Type};
  llvm::SmallPtrSet<const clang::Type *, 16> Visited;
  for (int Budget = 512; !Work.empty() && Budget > 0; --Budget) {
    const QualType Each = Work.pop_back_val().getCanonicalType();
    if (!Visited.insert(Each.getUnqualifiedType().getTypePtr()).second)
      continue;
    if (Each->isReferenceType() || Each->isAnyPointerType()) {
      const QualType To = Each->getPointeeType().getCanonicalType();
      if (To->isVoidType() ||
          To.getUnqualifiedType().getTypePtr() == Target)
        return true;
      Work.push_back(To);
      continue;
    }
    if (const auto *Array = dyn_cast<ArrayType>(Each.getTypePtr())) {
      Work.push_back(Array->getElementType());
      continue;
    }
    const auto *Record = Each->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition())
      continue;
    Record = Record->getDefinition();
    for (const FieldDecl *Member : Record->fields())
      Work.push_back(Member->getType());
    for (const CXXBaseSpecifier &Base : Record->bases())
      Work.push_back(Base.getType());
  }
  return !Work.empty();
}

namespace {
/// The classes related to the listed containers met so far (D3).
struct CRelatedClasses {
  /// A related class (canonical) and its container (canonical).
  llvm::DenseMap<const CXXRecordDecl *, const CXXRecordDecl *> Related;
  /// The containers whose related classes are known.
  llvm::DenseSet<const CXXRecordDecl *> Expanded;
  /// The classes relatedContainerOf found related to none.
  llvm::DenseSet<const CXXRecordDecl *> NotRelated;
  /// Of each related class, by its pattern (patternOf: what the class is an
  /// instantiation of, or the class itself), its container: what the
  /// expansion of every listed container template of the unit found, once
  /// before the first answer (expandAllRelated), so that whether a class is
  /// related doesn't depend on the order of the questions.
  llvm::DenseMap<const CXXRecordDecl *, const CXXRecordDecl *> ByPattern;
  bool bAllExpanded = false;
};
} // namespace

/// Whether \p Record is an actor, or declares (also by a base, or in a
/// member it holds by value, at any depth) a member declared DMibActorEntries
/// or DMibActorPhaseFlag: such a class is the user's, never a class related
/// to a listed container.
static bool usersHolder(const CXXRecordDecl *Record) {
  llvm::SmallVector<const CXXRecordDecl *, 8> Work{Record};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const CXXRecordDecl *Each = Work.pop_back_val();
    if (!Each || !Each->hasDefinition() ||
        !Visited.insert(Each->getCanonicalDecl()).second)
      continue;
    Each = Each->getDefinition();
    if (derivesFromActorClass(Each))
      return true;
    for (const FieldDecl *Field : Each->fields()) {
      if (annotatedPhases(Field, AnnotationActorEntries) ||
          annotatedPhases(Field, AnnotationActorPhaseFlag))
        return true;
      Work.push_back(Field->getType()->getBaseElementTypeUnsafe()
                         ->getAsCXXRecordDecl());
    }
    for (const CXXBaseSpecifier &Base : Each->bases())
      Work.push_back(Base.getType()->getAsCXXRecordDecl());
  }
  return false;
}

/// The related classes of an AST, per vocabulary (the entry lists decide
/// what a container's functions give): dropped with the AST's facts
/// (astCache, releaseAstFacts), never keyed by an address another AST can
/// have.
struct CRelatedClassesOfAst {
  llvm::DenseMap<const CVocabulary *, CRelatedClasses> ByVocabulary;
};

static CRelatedClasses &relatedClasses(const ASTContext &Context) {
  return astCache<CRelatedClassesOfAst>(Context).ByVocabulary[&vocabulary()];
}

/// The classes in \p Type's template arguments, at any depth.
static void argumentClasses(QualType Type,
                            llvm::SmallPtrSetImpl<const CXXRecordDecl *> &Out,
                            unsigned Depth = 0) {
  if (Type.isNull() || Depth > 8)
    return;
  Type = Type.getNonReferenceType();
  while (Type->isPointerType() || Type->isArrayType())
    Type = Type->isPointerType() ? Type->getPointeeType()
                                 : QualType(Type->getBaseElementTypeUnsafe(), 0);
  const auto *Record = Type->getAsCXXRecordDecl();
  if (!Record || !Out.insert(Record->getCanonicalDecl()).second)
    return;
  if (const auto *Specialization =
          dyn_cast<ClassTemplateSpecializationDecl>(Record))
    for (const TemplateArgument &Argument :
         Specialization->getTemplateArgs().asArray())
      if (Argument.getKind() == TemplateArgument::Type)
        argumentClasses(Argument.getAsType(), Out, Depth + 1);
}

/// The record a type names, through references, pointers and arrays.
static const CXXRecordDecl *namedRecord(QualType Type) {
  if (Type.isNull())
    return nullptr;
  Type = Type.getNonReferenceType();
  while (Type->isPointerType() || Type->isArrayType())
    Type = Type->isPointerType() ? Type->getPointeeType()
                                 : QualType(Type->getBaseElementTypeUnsafe(), 0);
  return Type->getAsCXXRecordDecl();
}

/// What \p Record is an instantiation of (a class template's pattern, the
/// member class of a class template it was instantiated from), or itself;
/// canonical.
static const CXXRecordDecl *patternOf(const CXXRecordDecl *Record) {
  for (int Depth = 0; Record && Depth < 16; ++Depth) {
    const CXXRecordDecl *From = nullptr;
    if (const auto *Specialization =
            dyn_cast<ClassTemplateSpecializationDecl>(Record))
      From = Specialization->getSpecializedTemplate()->getTemplatedDecl();
    else if (const CXXRecordDecl *Member =
                 Record->getInstantiatedFromMemberClass())
      From = Member;
    if (!From)
      break;
    Record = From;
  }
  return Record ? Record->getCanonicalDecl() : nullptr;
}

static void expandRelated(const CXXRecordDecl *Container,
                          const CListLists &Lists, const ASTContext &Context) {
  CRelatedClasses &Cache = relatedClasses(Context);
  Container = Container->getCanonicalDecl();
  if (!Cache.Expanded.insert(Container).second)
    return;
  const CXXRecordDecl *Definition = Container->getDefinition();
  if (!Definition)
    return;
  const QualType ContainerType = Context.getCanonicalTagType(Definition);
  const DeclContext *Namespace = Definition->getEnclosingNamespaceContext();
  // (The user's elements: the classes of its template arguments.)
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Arguments;
  if (const auto *Specialization =
          dyn_cast<ClassTemplateSpecializationDecl>(Definition))
    for (const TemplateArgument &Argument :
         Specialization->getTemplateArgs().asArray())
      if (Argument.getKind() == TemplateArgument::Type)
        argumentClasses(Argument.getAsType(), Arguments);
  llvm::SmallVector<const CXXRecordDecl *, 8> Work{Definition};
  auto Consider = [&](const CXXRecordDecl *Record) {
    if (!Record || Record->isLambda())
      return;
    Record = Record->getCanonicalDecl();
    if (Record == Container || Arguments.contains(Record) ||
        Cache.Related.contains(Record))
      return;
    const CXXRecordDecl *Defined =
        Record->getDefinition() ? Record->getDefinition() : Record;
    if (!Namespace->Encloses(Defined->getEnclosingNamespaceContext()) ||
        isListedContainer(Context.getCanonicalTagType(Defined), Context) ||
        usersHolder(Defined))
      return;
    Cache.Related[Record] = Container;
    Work.push_back(Defined);
  };
  while (!Work.empty()) {
    const CXXRecordDecl *Class = Work.pop_back_val();
    // (A member class of the container's specialization the unit doesn't
    // define: the class template's own definition of it, its declarations
    // the same.)
    if (!Class->hasDefinition())
      if (const CXXRecordDecl *Pattern = Class->getTemplateInstantiationPattern())
        Class = Pattern;
    if (!Class->hasDefinition())
      continue;
    Class = Class->getDefinition();
    const bool bContainer = Class->getCanonicalDecl() == Container;
    for (const Decl *Member : Class->decls())
      if (const auto *Nested = dyn_cast<CXXRecordDecl>(Member);
          Nested && !Nested->isImplicit())
        Consider(Nested);
    // (Its member functions, and the specializations of its member function
    // templates the unit has.)
    llvm::SmallVector<const CXXMethodDecl *, 32> Methods(Class->methods());
    for (const Decl *Member : Class->decls())
      if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Member))
        for (const FunctionDecl *Specialization :
             snapshotOf(Template->specializations()))
          if (const auto *Method = dyn_cast<CXXMethodDecl>(Specialization))
            Methods.push_back(Method);
    for (const CXXMethodDecl *Method : Methods) {
      if (bContainer) {
        // (Of the container itself: what the lists say makes an iterator
        // or a view, or gives an entry.)
        CListUse Use;
        Use.Callee = Method;
        Use.Operand = EListOperand::Object;
        Use.Receiver = EListReceiver::Collection;
        Use.Collection = ContainerType;
        const EListEffect Effect = listEffectOf(Use, Lists, Context).Effect;
        if (Effect != EListEffect::MakesIterator &&
            Effect != EListEffect::MakesView &&
            !entryListingOf(Method).bGivesEntry)
          continue;
      }
      Consider(namedRecord(Method->getReturnType()));
    }
    if (!bContainer)
      for (const CXXBaseSpecifier &Base : Class->bases())
        Consider(Base.getType()->getAsCXXRecordDecl());
  }
}

/// Every listed container of the unit expanded (expandRelated), once: of a
/// class template, one listed specialization of it (its related classes are
/// those of the template's own declarations, recorded by their patterns);
/// a listed class that isn't one, itself.
static void expandAllRelated(const CListLists &Lists,
                             const ASTContext &Context) {
  CRelatedClasses &Cache = relatedClasses(Context);
  if (Cache.bAllExpanded)
    return;
  Cache.bAllExpanded = true;
  noteWholeUnitWalk(Context, "listed containers");
  struct CFind : RecursiveASTVisitor<CFind> {
    const ASTContext &Context;
    llvm::SmallVector<const CXXRecordDecl *, 16> Containers;
    explicit CFind(const ASTContext &Context) : Context(Context) {}
    bool shouldVisitTemplateInstantiations() const { return false; }
    // (Declarations only: no class declared in a function's body is a
    // listed container.)
    bool TraverseStmt(Stmt *) { return true; }
    bool VisitClassTemplateDecl(ClassTemplateDecl *Template) {
      if (Template != Template->getCanonicalDecl())
        return true;
      for (const ClassTemplateSpecializationDecl *Each :
           snapshotOf(Template->specializations()))
        if (Each->hasDefinition() &&
            isListedContainer(Context.getCanonicalTagType(Each->getDefinition()),
                              Context)) {
          Containers.push_back(Each->getDefinition());
          break;
        }
      return true;
    }
    bool VisitCXXRecordDecl(CXXRecordDecl *Record) {
      if (Record->isThisDeclarationADefinition() &&
          !Record->getDescribedClassTemplate() &&
          !isa<ClassTemplateSpecializationDecl>(Record) &&
          !Record->isDependentContext() &&
          isListedContainer(Context.getCanonicalTagType(Record), Context))
        Containers.push_back(Record);
      return true;
    }
  } Find(Context);
  Find.TraverseDecl(Context.getTranslationUnitDecl());
  for (const CXXRecordDecl *Container : Find.Containers)
    expandRelated(Container, Lists, Context);
  for (const auto &[Record, Container] : Cache.Related)
    Cache.ByPattern.try_emplace(patternOf(Record), Container);
}

const CXXRecordDecl *relatedContainerKnown(const CXXRecordDecl *Class,
                                           const ASTContext &Context) {
  if (!Class)
    return nullptr;
  CRelatedClasses &Cache = relatedClasses(Context);
  const CXXRecordDecl *Canonical = Class->getCanonicalDecl();
  if (const auto It = Cache.Related.find(Canonical); It != Cache.Related.end())
    return It->second;
  // (Of a class the template's own declarations relate: its pattern's.)
  if (const auto It = Cache.ByPattern.find(patternOf(Class));
      It != Cache.ByPattern.end() && !usersHolder(Class))
    return It->second;
  // (A class of the container's own namespace made with the container
  // itself as a template argument, its iterator or view however a function
  // makes it, `TCMapIterator<TCMap<K, V>, ...>`.)
  if (const auto *Specialization =
          dyn_cast<ClassTemplateSpecializationDecl>(Class);
      Specialization && !usersHolder(Class))
    for (const TemplateArgument &Argument :
         Specialization->getTemplateArgs().asArray())
      if (Argument.getKind() == TemplateArgument::Type)
        if (const CXXRecordDecl *Container =
                namedRecord(Argument.getAsType());
            Container && Container->hasDefinition() &&
            isListedContainer(
                Context.getCanonicalTagType(Container->getDefinition()),
                Context) &&
            Container->getDefinition()->getEnclosingNamespaceContext()->Encloses(
                Class->getEnclosingNamespaceContext())) {
          Cache.Related[Canonical] = Container->getCanonicalDecl();
          return Container->getCanonicalDecl();
        }
  return nullptr;
}

void registerAllListedContainers(const CListLists &Lists,
                                 const ASTContext &Context) {
  expandAllRelated(Lists, Context);
}

void registerListedContainer(QualType Type, const CListLists &Lists,
                             const ASTContext &Context) {
  const CXXRecordDecl *Record = namedRecord(Type);
  if (Record && Record->hasDefinition() &&
      isListedContainer(Context.getCanonicalTagType(Record->getDefinition()),
                        Context))
    expandRelated(Record, Lists, Context);
}

const CXXRecordDecl *relatedContainerOf(const CXXRecordDecl *Class,
                                        const CListLists &Lists,
                                        const ASTContext &Context) {
  if (!Class || Class->isLambda())
    return nullptr;
  expandAllRelated(Lists, Context);
  CRelatedClasses &Cache = relatedClasses(Context);
  const CXXRecordDecl *Canonical = Class->getCanonicalDecl();
  if (const auto It = Cache.Related.find(Canonical); It != Cache.Related.end())
    return It->second;
  if (Cache.NotRelated.contains(Canonical))
    return nullptr;
  // (Its containers: an enclosing class, a template argument's class.)
  for (const DeclContext *In = Class->getDeclContext(); In; In = In->getParent())
    if (const auto *Enclosing = dyn_cast<CXXRecordDecl>(In))
      registerListedContainer(Context.getCanonicalTagType(Enclosing), Lists,
                              Context);
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Arguments;
  if (const auto *Specialization =
          dyn_cast<ClassTemplateSpecializationDecl>(Class))
    for (const TemplateArgument &Argument :
         Specialization->getTemplateArgs().asArray())
      if (Argument.getKind() == TemplateArgument::Type)
        argumentClasses(Argument.getAsType(), Arguments);
  for (const CXXRecordDecl *Argument : Arguments)
    if (Argument->hasDefinition())
      registerListedContainer(Context.getCanonicalTagType(Argument), Lists,
                              Context);
  if (const auto It = Cache.Related.find(Canonical); It != Cache.Related.end())
    return It->second;
  const CXXRecordDecl *Known = relatedContainerKnown(Class, Context);
  if (!Known)
    Cache.NotRelated.insert(Canonical);
  return Known;

}

bool derivesFromActorClass(const CXXRecordDecl *Record) {
  llvm::SmallVector<const CXXRecordDecl *, 8> Work{Record};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const CXXRecordDecl *Current = Work.pop_back_val();
    if (!Current || !Current->hasDefinition() ||
        !Visited.insert(Current->getCanonicalDecl()).second)
      continue;
    // (The framework's actor class, by its qualified name: a class named
    // CActor in another namespace is no actor.)
    if (isNamedAs(Current, "::NMib::NConcurrency::CActor"))
      return true;
    for (const CXXBaseSpecifier &Base : Current->getDefinition()->bases())
      Work.push_back(Base.getType()->getAsCXXRecordDecl());
  }
  return false;
}

void heldFields(QualType Type,
                llvm::function_ref<bool(const FieldDecl *)> Holds,
                llvm::SmallVectorImpl<const FieldDecl *> &Held,
                llvm::DenseSet<const CXXRecordDecl *> *Empty) {
  const size_t nBefore = Held.size();
  // The type of what a member of a type holds by value: itself, or the
  // elements of an array.
  auto HeldType = [](QualType Of) {
    return QualType(Of->getBaseElementTypeUnsafe(), 0);
  };
  // Each class once, also of a deep hierarchy, or one that holds itself
  // through an owning pointer, also the elements of an array that is
  // replaced as a whole, `fg_Swap(mp_States, Empty)`.
  llvm::SmallVector<QualType, 8> Work{HeldType(Type)};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const auto *Record = Work.pop_back_val()->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition() ||
        (Empty && Empty->contains(Record->getDefinition())) ||
        !Visited.insert(Record->getDefinition()).second)
      continue;
    Record = Record->getDefinition();
    // But not through a handle to an actor, which is of another object; a
    // pimpl struct, which derives from CActorInternal, is the actor's own
    // state, whose collections replacing its owner ends.
    if (const QualType Owned = ownedType(Record); !Owned.isNull()) {
      if (const CXXRecordDecl *OwnedRecord = Owned->getAsCXXRecordDecl();
          OwnedRecord && !derivesFromActorClass(OwnedRecord))
        Work.push_back(Owned);
      continue;
    }
    for (const FieldDecl *Field : Record->fields())
      if (Holds(Field))
        Held.push_back(Field);
      else if (const QualType Element = HeldType(Field->getType());
               !Element->isReferenceType() && !Element->isPointerType())
        Work.push_back(Element);
    for (const CXXBaseSpecifier &Base : Record->bases())
      Work.push_back(Base.getType());
  }
  if (Empty && Held.size() == nBefore)
    Empty->insert(Visited.begin(), Visited.end());
}

bool standardCallsNothing(const CallExpr *Call) {
  const FunctionDecl *Callee = Call->getDirectCallee();
  if (!Callee || !Callee->isInStdNamespace())
    return false;
  // Not one that calls what it is given, like `std::invoke` or `std::async`,
  // also an algorithm given a function object.
  if (Callee->getIdentifier() &&
      llvm::is_contained({StringRef("invoke"), StringRef("invoke_r"),
                          StringRef("apply"), StringRef("bind"),
                          StringRef("bind_front"), StringRef("bind_back"),
                          StringRef("mem_fn"), StringRef("visit"),
                          StringRef("async"), StringRef("thread"),
                          StringRef("jthread"), StringRef("function")},
                         identifierTextOf(Callee)))
    return false;
  return llvm::none_of(Call->arguments(), [](const Expr *Argument) {
    const QualType Type = Argument->getType().getNonReferenceType();
    if (Type->isFunctionPointerType() || Type->isMemberFunctionPointerType())
      return true;
    const CXXRecordDecl *Record = Type->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition())
      return false;
    if (Record->isLambda())
      return true;
    return llvm::any_of(Record->getDefinition()->methods(),
                        [](const CXXMethodDecl *Method) {
                          return Method->getOverloadedOperator() == OO_Call;
                        });
  });
}

/// The types the template instantiations \p Owner's code is in are made
/// with (its function's and enclosing classes' template type arguments), and
/// what they are made from (their pointees, elements, own arguments).
void instantiationTypes(const Decl *Owner,
                               llvm::SmallPtrSetImpl<const clang::Type *> &Out) {
  llvm::SmallVector<TemplateArgument, 8> Work;
  for (const DeclContext *In =
           !Owner                   ? nullptr
           : isa<DeclContext>(Owner) ? cast<DeclContext>(Owner)
                                     : Owner->getDeclContext();
       In; In = In->getParent()) {
    if (const auto *Function = dyn_cast<FunctionDecl>(In))
      if (const TemplateArgumentList *Arguments =
              Function->getTemplateSpecializationArgs())
        Work.append(Arguments->asArray().begin(), Arguments->asArray().end());
    if (const auto *Class = dyn_cast<ClassTemplateSpecializationDecl>(In))
      Work.append(Class->getTemplateArgs().asArray().begin(),
                  Class->getTemplateArgs().asArray().end());
  }
  // (Also what an argument is made from: `TCVariant<int, CState>` gives
  // its code `CState`.)
  for (int Budget = 256; !Work.empty() && Budget > 0; --Budget) {
    const TemplateArgument Argument = Work.pop_back_val();
    if (Argument.getKind() == TemplateArgument::Pack) {
      Work.append(Argument.pack_begin(), Argument.pack_end());
      continue;
    }
    if (Argument.getKind() != TemplateArgument::Type)
      continue;
    QualType Each = Argument.getAsType().getCanonicalType().getUnqualifiedType();
    while (Each->isPointerType() || Each->isReferenceType())
      Each = Each->getPointeeType().getCanonicalType().getUnqualifiedType();
    if (!Out.insert(Each.getTypePtr()).second)
      continue;
    if (const auto *Class = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
            Each->getAsCXXRecordDecl()))
      Work.append(Class->getTemplateArgs().asArray().begin(),
                  Class->getTemplateArgs().asArray().end());
  }
}

/// Whether \p Function is the own code of \p Holder's class or of an actor:
/// a member function of an actor's class or of \p Holder's own class (or a
/// class related to it by derivation), or a closure written in one.
static bool ownCodeOf(const Decl *Function, const CXXRecordDecl *Holder) {
  // The class whose member function it is, past the closures it is written
  // in (a lambda's call operator: the function the lambda is written in); of
  // a default member initializer, its member's class.
  const DeclContext *In = isa<DeclContext>(Function)
                              ? cast<DeclContext>(Function)
                              : Function->getDeclContext();
  while (In) {
    const auto *Method = dyn_cast<CXXMethodDecl>(In);
    if (!Method || !Method->getParent()->isLambda())
      break;
    In = Method->getParent()->getDeclContext();
    while (In && !isa<FunctionDecl>(In) && !isa<CXXRecordDecl>(In))
      In = In->getParent();
  }
  const CXXRecordDecl *Own = nullptr;
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(In))
    Own = Method->getParent();
  else if (const auto *Class = dyn_cast_or_null<CXXRecordDecl>(In))
    Own = Class;
  if (!Own || !Own->hasDefinition())
    return false;
  Own = Own->getDefinition();
  const CXXRecordDecl *Of =
      Holder->hasDefinition() ? Holder->getDefinition() : Holder;
  return derivesFromActorClass(Own) ||
         Own->getCanonicalDecl() == Of->getCanonicalDecl() ||
         (Of->hasDefinition() &&
          (Own->isDerivedFrom(Of) || Of->isDerivedFrom(Own)));
}

/// Whether the closure class \p Closure is written in an instantiation of a
/// template (a function template's specialization or a member of a class
/// template's): its captures' types are the template's.
static bool writtenInInstantiation(const CXXRecordDecl *Closure) {
  for (const DeclContext *In = Closure->getDeclContext(); In;
       In = In->getParent()) {
    if (const auto *Function = dyn_cast<FunctionDecl>(In);
        Function && Function->getTemplateInstantiationPattern())
      return true;
    if (isa<ClassTemplateSpecializationDecl>(In))
      return true;
  }
  return false;
}

bool genericParameter(const FunctionDecl *Function, unsigned Index,
                      const CXXRecordDecl *Holder, const ASTContext &Context) {
  if (!Function || !Holder)
    return false;
  // (An inheriting constructor's parameters are the inherited
  // constructor's, `using CBase::CBase;`.)
  if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Function);
      Constructor && Constructor->isInheritingConstructor())
    if (const CXXConstructorDecl *Inherited =
            Constructor->getInheritedConstructor().getConstructor())
      Function = Inherited;
  const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern();
  if (!Pattern)
    return false;
  QualType Declared, Given;
  if (Index == ~0u) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Function);
    const auto *Written = dyn_cast<CXXMethodDecl>(Pattern);
    if (!Method || !Written || !Method->isImplicitObjectMemberFunction())
      return false;
    Declared = Written->getThisType();
    Given = Method->getThisType();
  } else {
    if (Index >= Function->getNumParams() || !Pattern->getNumParams())
      return false;
    // (The pattern's parameter it is made from: a pack takes the rest.)
    unsigned Written = 0;
    for (unsigned i = 0; i < Index && Written + 1 < Pattern->getNumParams();
         ++i)
      if (!Pattern->getParamDecl(Written)->isParameterPack())
        ++Written;
    Declared = Pattern->getParamDecl(Written)->getType();
    Given = Function->getParamDecl(Index)->getType();
  }
  if (!Declared->isInstantiationDependentType())
    return false;
  // What the parameter's type is made of here: the type, what it points or
  // refers to, its elements, its template arguments, and theirs.
  llvm::SmallPtrSet<const clang::Type *, 8> Types;
  llvm::SmallVector<QualType, 8> Work{Given};
  for (int Budget = 256; !Work.empty() && Budget > 0; --Budget) {
    QualType Each = Work.pop_back_val().getCanonicalType().getUnqualifiedType();
    if (Each->isPointerType() || Each->isReferenceType()) {
      Work.push_back(Each->getPointeeType());
      continue;
    }
    if (const ArrayType *Array = Context.getAsArrayType(Each)) {
      Work.push_back(Array->getElementType());
      continue;
    }
    if (!Types.insert(Each.getTypePtr()).second)
      continue;
    // (A closure is made of what it captures: a lambda written in a template,
    // whose captures' types depend on its parameters.)
    if (const CXXRecordDecl *Closure = Each->getAsCXXRecordDecl();
        Closure && Closure->isLambda() && writtenInInstantiation(Closure)) {
      // (Not its `this`: the object of the code it is written in, judged as
      // that code is.)
      llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
      FieldDecl *ThisCapture = nullptr;
      Closure->getCaptureFields(Captures, ThisCapture);
      for (const FieldDecl *Capture : Closure->fields())
        if (Capture != ThisCapture)
          Work.push_back(Capture->getType());
    }
    if (const auto *Class = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
            Each->getAsCXXRecordDecl())) {
      llvm::SmallVector<TemplateArgument, 4> Arguments(
          Class->getTemplateArgs().asArray());
      while (!Arguments.empty()) {
        const TemplateArgument Argument = Arguments.pop_back_val();
        if (Argument.getKind() == TemplateArgument::Pack)
          Arguments.append(Argument.pack_begin(), Argument.pack_end());
        else if (Argument.getKind() == TemplateArgument::Type)
          Work.push_back(Argument.getAsType());
      }
    }
  }
  const QualType Of = Context.getCanonicalTagType(Holder);
  return Types.contains(Of.getCanonicalType().getUnqualifiedType().getTypePtr()) &&
         !ownCodeOf(Function, Holder);
}

bool closureInGenericInstantiation(const FunctionDecl *Function,
                                   const CXXRecordDecl *Holder,
                                   const ASTContext &Context) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  if (!Method || !Holder || !Method->getParent()->isLambda() ||
      !writtenInInstantiation(Method->getParent()))
    return false;
  // (What the enclosing instantiations are made of, from the closure class
  // outwards: not the closure's own call operator's arguments, a generic
  // lambda's, which are its parameters' (genericParameter).)
  llvm::SmallPtrSet<const clang::Type *, 16> Types;
  instantiationTypes(Method->getParent(), Types);
  const QualType Of = Context.getCanonicalTagType(Holder);
  return Types.contains(
             Of.getCanonicalType().getUnqualifiedType().getTypePtr()) &&
         !ownCodeOf(Function, Holder);
}

bool dependentMember(const FieldDecl *Field) {
  const auto *Class = Field ? dyn_cast<CXXRecordDecl>(Field->getParent()) : nullptr;
  const CXXRecordDecl *Pattern =
      Class ? Class->getTemplateInstantiationPattern() : nullptr;
  if (!Pattern || !Field->getIdentifier())
    return false;
  for (const FieldDecl *Written : Pattern->fields())
    if (Written->getIdentifier() == Field->getIdentifier())
      return Written->getType()->isInstantiationDependentType();
  return false;
}

void holderClasses(QualType Type,
                   llvm::function_ref<bool(const FieldDecl *)> Holds,
                   llvm::SmallVectorImpl<const CXXRecordDecl *> &Out) {
  const auto *Class =
      Type.getNonReferenceType()->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
  if (!Class)
    return;
  Out.push_back(Class->getCanonicalDecl());
  llvm::SmallVector<const FieldDecl *, 4> Held;
  heldFields(Type.getNonReferenceType(), Holds, Held);
  for (const FieldDecl *Field : Held)
    if (const auto *Declaring = dyn_cast<CXXRecordDecl>(Field->getParent());
        Declaring && !llvm::is_contained(Out, Declaring->getCanonicalDecl()))
      Out.push_back(Declaring->getCanonicalDecl());
}

llvm::ArrayRef<llvm::StringRef> holderReplacingNames() {
  static const llvm::StringRef Names[] = {
      "f_Clear", "clear",   "reset",       "f_Reset",
      "f_Detach", "release", "f_CreateNew", "emplace"};
  return Names;
}

bool replacesHeld(const CXXMethodDecl *Method, const CXXRecordDecl *Record) {
  if (!Method || !Record || !Record->hasDefinition() ||
      !Method->getIdentifier() ||
      !llvm::is_contained(holderReplacingNames(), Method->getName()))
    return false;
  return !Method->isConst() || !ownedType(Record->getDefinition()).isNull();
}

} // namespace clang::tidy::malterlib
