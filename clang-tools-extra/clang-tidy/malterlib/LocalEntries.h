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

/// The entries declaration of \p Function, of its declarations, the pattern
/// it is instantiated from, or its template.
std::optional<CLocalDeclared> localDeclaredEntries(const FunctionDecl *Function);

/// The index of an iterator class's (or an unnamed) element.
inline constexpr unsigned LocalNoElement = ~0u;

/// The class that declares, by `DMibEntryContainer(Parameter)`, which of its
/// template parameters is its element (\p Record or a class it is nested in),
/// with the parameter's index; or an iterator class declared
/// `DMibEntryIterator` (the index LocalNoElement).
std::pair<const CXXRecordDecl *, unsigned>
localAnnotatedContainer(const CXXRecordDecl *Record);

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
