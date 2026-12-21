// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// std::launder and __builtin_launder give their argument back, for every rule; std::start_lifetime_as doesn't keep the
// designation (R56, B6).
#include "malterlib-actor-phase.h"
#include "mal250-pin-std.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CD { int m_V = 0; };
struct CBox { CD m_D; };
inline CD g_D;
void fg_Need(DMibStaticStorage CD const *_p);
CD *f_1(DMibReturnsPart() CBox &_b) { return std::launder(&_b.m_D); } // C [2.4.1]
CD *f_2(DMibReturnsPart() CBox &_b) { return __builtin_launder(&_b.m_D); } // C [2.4.1]
void f_3() { fg_Need(std::launder(&g_D)); fg_Need(__builtin_launder(&g_D)); } // C [2.4.1]
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CState mp_State;
	void f_1() { CMap *p = std::launder(&mp_M); (void)p->f_FindEqual(1); } // C [2.4.1] a local that refers to it
	DMibActorPhase(Destroy) void fp_1() { std::launder(&mp_M)->f_Clear(); std::launder(&mp_State)->m_Items.f_Clear(); } // C [2.4.1] the own object
	void f_21() { std::launder(&mp_M)->f_Clear(); } // W [2.4.1]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}by 'f_Clear'{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}by 'f_Clear'{{.*}}
};
