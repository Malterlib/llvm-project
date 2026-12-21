// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
void f_1() { auto p = &CListed::f_Remove; (void)p; } // W [4.4.7]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
void f_2() { auto p = &CListed::f_Add; (void)p; } // W [4.4.7]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
void f_3() { auto p = &CListed::f_Replace; (void)p; } // W [4.4.7]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
void f_4() { auto p = &CListed::f_Items; (void)p; } // W [4.4.7] a result that is a collection
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
void f_5() { void (*p)(CD &) = &fg_Unlink; (void)p; } // W [4.4.7]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
void f_6() { void (*p)(CState &) = &fg_End; (void)p; } // W [4.4.7]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
void f_7() { void (*p)(CState &) = &fg_MoveFrom; (void)p; } // W [4.4.7]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
void f_8() { void (*p)(CState *) = &fg_Make; (void)p; } // W [4.4.7]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
void f_14() { auto p = &CListed::f_Release; (void)p; } // W(KEPT) [4.4.7]
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
