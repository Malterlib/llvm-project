// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A conversion that loses a declaration which the collection rule and the phase rule read is reported with every option, since
// those rules are always on; one that only the lifetime rule and the callable rule read is reported with KeptConstParameters
// (R50, R55 C2).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CD { int m_V = 0; };
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CListed
{
	DMibRemovesEntries void f_Remove(int _i);
	DMibAddsEntry void f_Add(int _i);
	DMibReplacesHeldValue void f_Replace();
	DMibKeepsEntries void f_Step();
	int f_Count() const;
	DMibActorEntries(Destroy) CMap &f_Items();
	DMibReleasesOwned CD *f_Release();
};
void fg_Unlink(DMibUnlinksEntry CD &_D);
void fg_End(DMibEndsArgument CState &_State);
void fg_MoveFrom(DMibMovesFromArgument CState &_State);
void fg_Make(DMibConstructsInPlace CState *_pState);
DMibActorPhase(Destroy) void fg_InPhase(CD &_D);
void fg_Keep(DMibKeepsArgument CD const &_D);
CD const &fg_Part(DMibReturnsPart() CD const &_D);
void fg_Run(DMibRunsGivenFunctionInPlace TCFunction<void ()> const &_f);
void fg_NotGiven([[clang::annotate("malterlib-not-given-back")]] CD const &_D);
DMibFreshStorage CD *fg_New();
void fg_ActorEntries(DMibActorEntries(Destroy) CMap &_Map);
void f_9() { void (*p)(CD &) = &fg_InPhase; (void)p; } // W [4.4.7]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:33: warning: 'fg_InPhase' runs only in the Destroy phase of its actor, but a pointer to it is taken here, which can be called outside of it or on another{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:33: warning: 'fg_InPhase' runs only in the Destroy phase of its actor, but a pointer to it is taken here, which can be called outside of it or on another{{.*}}
void f_11() { void (*p)(CD const &) = &fg_Keep; (void)p; } // W(KEPT) [4.4.7] what the lifetime rule reads
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:40: warning: 'fg_Keep' is declared DMibKeepsArgument, which its callers rely on, but it is converted here to what carries no declaration (a pointer, a po{{.*}}
void f_12() { CD const &(*p)(CD const &) = &fg_Part; (void)p; } // W(KEPT) [4.4.7]
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:45: warning: 'fg_Part' is declared DMibReturnsPart, which its callers rely on, but it is converted here to what carries no declaration (a pointer, a poin{{.*}}
void f_13() { void (*p)(TCFunction<void ()> const &) = &fg_Run; (void)p; } // W(KEPT) [4.4.7]
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:57: warning: 'fg_Run' is declared DMibRunsGivenFunctionInPlace, which its callers rely on, but it is converted here to what carries no declaration (a poi{{.*}}
void f_21() { auto p = &CListed::f_Count; auto q = &CListed::f_Step; (void)p; (void)q; } // C [4.4.3] not counted: the loss only makes a caller stricter
void f_22() { void (*p)(CD const &) = &fg_NotGiven; CD *(*q)() = &fg_New; (void)p; (void)q; } // C [4.4.3] not counted
void f_23() { void (*p)(CMap &) = &fg_ActorEntries; (void)p; } // C [4.4.3] the argument is reported at the call
void f_24() { void (*p)(DMibUnlinksEntry CD &) = &fg_Unlink; void (*q)(DMibEndsArgument CState &) = &fg_End; (void)p; (void)q; } // C [4.4.2] carried by the declarator
