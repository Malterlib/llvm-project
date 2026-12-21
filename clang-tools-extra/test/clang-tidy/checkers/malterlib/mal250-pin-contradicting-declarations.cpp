// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Declarations that can't both be true are a misuse reported at the declaration, and neither is credited; those that say
// different things both hold (1.5.1).
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
struct CD { int m_V = 0; };
template <typename t_CData> struct DMibEntryContainer(t_CData) TCOdd
{
	DMibRemovesEntries void f_Removes(); // C [1.5.2]
	DMibKeepsEntries void f_Keeps(); // C [1.5.2]
	DMibAddsEntry void f_Adds(); // C [1.5.2]
};
inline TCOdd<int> g_Odd;
void fg_Keeps(DMibKeepsArgument CD const &_D); // C [1.5.2]
void fg_NotGiven(DMibNotGivenBack CD const &_D); // C [1.5.2]
void fg_Ends(DMibEndsArgument CD &_D); // C [1.5.2]
void fg_KeepsStatic(DMibKeepsArgument DMibStaticStorage CD const *_p); // C [1.5.1] both are true
DMibFreshStorage CD *fg_New(DMibReturnsPart() CD const &_D); // C [1.5.1] new storage that holds a view of it
struct CPool : NMib::NConcurrency::CPhaseActor
{
	DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, CD> mp_M;
	DMibActorEntryCleared(mp_M) DMibActorEntriesOf(mp_M) CD *mp_pBoth = nullptr; // W [1.5.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:59: warning: 'mp_pBoth' is declared to be cleared with the entry of 'mp_M' it points to (DMibActorEntryCleared), but it is also declared DMibActorEntries{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:59: warning: 'mp_pBoth' is declared to be cleared with the entry of 'mp_M' it points to (DMibActorEntryCleared), but it is also declared DMibActorEntries{{.*}}
	DMibActorEntryCleared(mp_M) DMibStaticStorage CD *mp_pStatic = nullptr; // W [1.5.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_pStatic' is declared to be cleared with the entry of 'mp_M' it points to (DMibActorEntryCleared), but it is also declared DMibActorEntri{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:52: warning: 'mp_pStatic' is declared to be cleared with the entry of 'mp_M' it points to (DMibActorEntryCleared), but it is also declared DMibActorEntri{{.*}}
};
