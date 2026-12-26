//===--- LocalEntries.h - clang-tidy ----------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The declarations the local collection rule of malterlib-actor-phase reads
// (DebugPhaseRows `local`; the rows are CVerification::localUses in
// FlowRules.cpp): what a declaration says of an annotated collection, of a
// container's member functions and of their parameters, and the texts of its
// reports. Nothing here reads a function body.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LOCALENTRIES_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LOCALENTRIES_H

#include "ListEffects.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/Attr.h"
#include <optional>
#include <string>

namespace clang::tidy::malterlib::flow {

/// The configuration of the local collection rule: the lists for code that
/// can't be annotated (without them, a container that declares its element is
/// asked about by its declarations alone).
struct CLocalEntriesConfig {
  const CListLists *Lists = nullptr;
};

/// The annotation \p Name on \p D or a declaration of it (of a parameter of
/// an instantiated function, as its pattern declares it).
const AnnotateAttr *localAnnotation(const Decl *D, llvm::StringRef Name);

/// The phases \p D (a member, a parameter, a variable, a function for its
/// result) is declared DMibActorEntries of, with ActorPhase_Owner.
std::optional<unsigned> localEntriesPhases(const Decl *D);


/// What a container's declaration says of one of its member functions:
/// Kind is one of "removes", "gives", "adds", "keeps"; Argument "key" or
/// "view" of gives.
struct CLocalDeclared {
  llvm::StringRef Kind;
  llvm::StringRef Argument;
  llvm::StringRef Macro;
};

/// `DMibKeepsEntriesIf(Condition)` on a member function of a container: it keeps
/// the entries when the condition, one constant expression that can depend on
/// template parameters, is true for the instantiation at hand, and is as one
/// nobody declares when it isn't (an operator with an explicit object
/// parameter, which takes the entries out of an rvalue).
inline constexpr llvm::StringLiteral AnnotationKeepsEntriesIf =
    "malterlib-keeps-entries-if";

/// Whether \p Attribute, a `DMibKeepsEntriesIf`, has its one condition.
bool localHasOneCondition(const AnnotateAttr *Attribute);

/// Where the `DMibKeepsEntriesIf` of a function, of an instantiation that of what it is
/// made from, is written: on its first declaration, with no other condition on a later
/// one. Anything else credits nothing.
enum class EKeepsIfPlace : uint8_t { First, NotFirst, OtherCondition };
EKeepsIfPlace localKeepsIfPlace(const FunctionDecl *Function);

/// The two words on this one declaration that can't both be true (removes with keeps or
/// adds, adds with keeps, two conditions), a misuse that credits neither; empty when
/// there are none.
std::pair<llvm::StringRef, llvm::StringRef>
localContradictingWords(const FunctionDecl *Declaration);

/// Whether the declarations of \p Function have two such words.
bool localContradictsItself(const FunctionDecl *Function);

/// The entries declaration of \p Function, of its declarations, the pattern
/// it is instantiated from, or its template. DMibRemovesEntries wins over any other word;
/// else none of a function whose words contradict each other.
std::optional<CLocalDeclared> localDeclaredEntries(const FunctionDecl *Function);

/// The index of an iterator class's (or an unnamed) element.
inline constexpr unsigned LocalNoElement = ~0u;

/// The class that declares, by `DMibEntryContainer(Parameter)`, which of its
/// template parameters is its element (\p Record or a class it is nested in),
/// with the parameter's index; or an iterator class declared
/// `DMibEntryIterator` (the index LocalNoElement).
std::pair<const CXXRecordDecl *, unsigned>
localAnnotatedContainer(const CXXRecordDecl *Record);

/// The member function whose own object is one that keeps its entries, in its body and in
/// the closures made there: it declares so (DMibKeepsEntries, DMibGivesEntry,
/// DMibAddsEntry), or the options' lists name it as one of its container (R350, R363).
struct CLocalOwnWord {
  const CXXMethodDecl *Method = nullptr;
  /// Whether it can add one.
  bool bAdds = false;
  /// Whether the lists say it, and what it is declared.
  bool bListed = false;
  llvm::StringRef Macro;
};
/// Of \p Owner, a member function or the call operator of a closure made in one; or none.
/// Not of a function that is declared DMibUnverified, or to remove entries.
std::optional<CLocalOwnWord> localOwnWord(const Decl *Owner, ASTContext &Context);

/// Whether the body of \p Owner, which has a word or is a closure's made in a function
/// that has one, has anything that can break it, by the types and declarations: a call on
/// an object of that class that doesn't keep the entries, an object of it given on, ended,
/// or written, and any kind of statement or expression that isn't known to do nothing.
/// One that has nothing isn't gone through; that no answer changes by it is a build
/// without it to show.
bool localCanBreakWord(const Decl *Owner, ASTContext &Context);

/// The options' lists for localOwnWord, which roots are asked by before the rule runs.
struct CLocalListsAsked {
  const CListLists *Lists = nullptr;
};

/// Whether \p This, in a body or a closure made there, is the object of a function that
/// has a word (localOwnWord), not the copy that a closure captured (`[*this]`): that
/// function.
const CXXMethodDecl *localOwnThis(const CXXThisExpr *This, ASTContext &Context);
/// The same of \p Parameter, the explicit object of a function, by reference.
const CXXMethodDecl *localOwnExplicit(const Decl *Parameter, ASTContext &Context);
/// Whether a closure between \p Owner, its call operator, and the function it is made in
/// has a copy of that function's object.
bool localCopiesThis(const Decl *Owner);

/// Whether \p Result, of a function that is called on an object of \p Class or given it,
/// can be that object: a pointer or a reference that isn't to const, to a class of its line.
bool localOwnLine(QualType Result, const CXXRecordDecl *Class);
/// Whether one of the two classes is the other or is derived from it.
bool localSameLine(const CXXRecordDecl *One, const CXXRecordDecl *Other);

struct CEntriesCall;
/// What is said where the function of \p Word calls \p Called on its own object, which
/// does \p Of; empty where that breaks nothing. With \p bOfFunction it is said of the
/// function, where it is defined.
std::string localBrokenWord(const CLocalOwnWord &Word, const CXXMethodDecl *Called,
                            const CEntriesCall &Of, bool &bOfFunction);

/// What a call does to the entries of the object it is called on.
enum class EEntriesCall {
  /// It takes entries out, or can (a declaration, or a list, says so).
  Removes,
  /// It can add one: said only of an object that is declared to keep its entries.
  Adds,
  /// It leaves them where they are.
  Keeps,
  /// No declaration and no list says what it does.
  NotListed,
  /// By its name no list knows more of it than that it isn't one that keeps them.
  Unsaid,
  /// It ends the object.
  Ends,
  /// It assigns the object as a whole.
  Assigns,
};

struct CEntriesCall {
  EEntriesCall Does = EEntriesCall::NotListed;
  /// What the lists or the declaration say, which tells what its result is.
  CListEffect Effect;
  /// A function whose declaration the lists contradict, and what to say of it.
  const CXXMethodDecl *Conflict = nullptr;
  std::string ConflictText;
};

/// THE answer for a call on an object with entries, \p Use of the object: asked where
/// the object is named, from outside or in the body of a function that has a word for its
/// own object (localUsesDecided). Of an object that is declared to
/// keep its entries the lists name only the functions of a container's own class: one of
/// the same name of a derived class, or of another base, declares nothing (R358).
CEntriesCall localCallOnObject(const CListUse &Use,
                               const CLocalEntriesConfig &Config,
                               const ASTContext &Context);

/// What \p Use does: by the container's declaration of the function where it
/// has one; else by the lists (without the configuration's lists, a container
/// that declares its element isn't asked about: a const function keeps
/// entries, any other isn't declared). A declaration and the lists that
/// disagree are a configuration error: \p Conflict is set to the function and
/// \p ConflictText to its text.
CListEffect localEffectOf(const CListUse &Use, const CLocalEntriesConfig &Config,
                          const ASTContext &Context,
                          const CXXMethodDecl **Conflict,
                          std::string *ConflictText);

/// Whether \p Method gives a key of the collection: by its declaration, else
/// by the lists.
bool localGivesKey(const FunctionDecl *Method, const CLocalEntriesConfig &Config);

/// Whether the collection \p Declared (a member, a variable, a parameter or a
/// function's result, by value, a reference or a pointer) is of the class
/// \p Function is a member of, a specialization of its class template, or a
/// class derived from it: the function belongs to that KIND of collection.
bool localOwnKind(const NamedDecl *Declared, const FunctionDecl *Function);

/// Whether linking an entry of the collection \p Declared by \p Linking takes
/// the entry out of it: the collection is of a class declared
/// `DMibIntrusiveCollection` (it links the objects it is given and never owns
/// them), or \p Linking is a function of the collection's own kind (a
/// transfer of a node between two collections of one node-owning kind, which
/// unlinks the entry from whichever of them it is in). Linked into a list of
/// another kind, an entry of a collection that owns its entries stays in it.
bool localLeavesOnLinking(const NamedDecl *Declared,
                          const FunctionDecl *Linking);

/// Whether \p Callee, a member function of a container, is declared or listed
/// to change its elements: to remove, move or add them. Its body is the
/// container's own code (D7, D18): free of the holder events on its own
/// storage, each call judged.
bool localMutatesElements(const FunctionDecl *Callee,
                          const CLocalEntriesConfig &Config,
                          const ASTContext &Context);

/// Whether \p Callee, a member function called on a list (the receiving
/// one), removes entries of it: declared `DMibRemovesEntries`, else named by
/// the lists' RemovingMethods. Given an entry, it removes it from the
/// receiving list only: an entry is by its contract an element of that list.
bool localRemovesFromReceiver(const FunctionDecl *Callee,
                              const CMemberCall &Call,
                              const CLocalEntriesConfig &Config,
                              const ASTContext &Context);

/// Whether a parameter of \p Callee unlinks the entry it is given: declared
/// `DMibUnlinksEntry`, or named by the lists' EntryUnlinkingMethods (of any
/// argument: the roots the local rule judges).
bool localUnlinksAnyEntry(const FunctionDecl *Callee);

/// Whether parameter \p iParameter of \p Callee is declared to make the
/// collection it is given lose entries (`DMibRemovesEntries`).
bool localRemovesParameter(const FunctionDecl *Callee, unsigned iParameter);

/// Whether parameter \p iParameter of \p Callee is declared to keep every entry
/// of the collection it is given where it is (`DMibKeepsEntries`), itself or by
/// what \p Callee overrides. The function's body is held to it
/// (localKeptByWord): the word credits nothing where that can't be
/// (localWordCanHold).
bool localKeepsParameter(const FunctionDecl *Callee, unsigned iParameter);

/// Whether the body of a function can be held to `DMibKeepsEntries` on
/// \p Parameter: a reference or a pointer to a container, or to a class that is
/// derived from one.
bool localWordCanHold(const ParmVarDecl *Parameter);

/// Whether \p D is a parameter declared so whose function's body is held to it:
/// each, but of a function declared `DMibUnverified`. In that body it is a collection
/// that never loses entries (localEntriesPhases), and none is added to it or
/// copied out of it either.
bool localKeptByWord(const Decl *D);

/// What a function's declaration says it does to what one of its parameters
/// designates (or, of a member function declared so, its object): ends it
/// (`DMibEndsArgument`), moves from it (`DMibMovesFromArgument`), or makes an
/// object in that storage (`DMibConstructsInPlace`). The declaration is the
/// contract: the function's body isn't judged for it, each call is.
enum class ELocalContract : uint8_t { None, Ends, MovesFrom, ConstructsInPlace };

/// The contract of parameter \p iParameter of \p Callee (-1: its object):
/// by its declaration, else by the lists for the library's own placement
/// functions (`std::destroy_at`, `std::construct_at`, of their first
/// parameter).
ELocalContract localArgumentContract(const FunctionDecl *Callee,
                                     int iParameter);

/// The first parameter of \p Callee whose argument its result refers to by
/// the parameter's declaration (resultRefersToParameter: `DMibForwardsArgument`
/// or `DMibReturnsPart`; D15), -1 when none is.
int localForwardedParameter(const FunctionDecl *Callee);

/// The element types of the container \p Type: by its declaration, else by
/// the lists.
void localElementTypes(QualType Type, const CLocalEntriesConfig &Config,
                       const ASTContext &Context,
                       llvm::SmallVectorImpl<QualType> &Out);

/// Whether \p Callee converts or writes what it is given as bytes (`memcpy`,
/// `memmove`, `memset`, `bit_cast`, `fg_BitCast`).
bool localBytesFunction(const FunctionDecl *Callee);

/// The beginning of each report: "'mp_Items' is declared to lose entries only
/// in Destroy" or "... to never lose entries".
std::string localWhat(const NamedDecl *Declared, unsigned Phases);

/// Whether \p Record is an actor: derived from the framework's
/// `NMib::NConcurrency::CActor`.
bool localFrameworkActor(const CXXRecordDecl *Record);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LOCALENTRIES_H
