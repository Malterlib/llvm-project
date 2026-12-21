// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The atomic stores and loads of the builtins on a declared pointer, and an atomic pointer that is declared nothing: a store is
// a store into it, a load proves nothing (2.3.5; R56, B7).
#include "malterlib-actor-phase.h"
#include "mal250-pin-std.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CD { int m_V = 0; };
inline constexpr CD gc_D;
inline CD const *g_pRaw = nullptr;
inline std::atomic<CD const *> g_Plain;
void fg_Need(DMibStaticStorage CD const *_p);
struct CSlot
{
	DMibStaticStorage CD const *m_c = nullptr;
};
void f_1() { g_Plain.store(&gc_D); (void)g_Plain.load(); } // C [2.3.5]
void f_21() { fg_Need(g_Plain.load()); } // W [2.3.5] a load of an undeclared slot
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:23: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:23: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	std::atomic<CMap *> mp_aPlain;
	void f_21() { mp_aPlain.store(&mp_M); } // W [2.3.5] a lost annotation
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:33: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'store', whose parameter '_p',{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:33: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'store', whose parameter '_p',{{.*}}
};
