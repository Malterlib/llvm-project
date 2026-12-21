// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// Declarations that can't both be true are a misuse reported at the declaration, and neither is credited; those that say
// different things both hold (1.5.1).
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
struct CD { int m_V = 0; };
void fg_KeepsNotGiven(DMibKeepsArgument DMibNotGivenBack CD const &_D); // W [1.5.2] kept, and never stored
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
void fg_EndsMoves(DMibEndsArgument DMibMovesFromArgument CD &_D); // W [1.5.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
void fg_EndsConstructs(DMibEndsArgument DMibConstructsInPlace CD *_pD); // W [1.5.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
void fg_MovesConstructs(DMibMovesFromArgument DMibConstructsInPlace CD &_D); // W [1.5.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
template <typename t_CData> struct DMibEntryContainer(t_CData) TCOdd
{
	DMibRemovesEntries DMibKeepsEntries void f_RemovesKeeps(); // W [1.5.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
	DMibRemovesEntries DMibAddsEntry void f_RemovesAdds(); // W [1.5.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
};
inline TCOdd<int> g_Odd;
struct CPool : NMib::NConcurrency::CPhaseActor
{
	DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, CD> mp_M;
};
