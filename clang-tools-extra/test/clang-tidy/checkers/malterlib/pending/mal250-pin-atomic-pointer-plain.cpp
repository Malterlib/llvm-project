// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
	void f_1() { __atomic_store_n(&m_c, &gc_D, __ATOMIC_RELEASE); } // C [2.3.5]
	void f_2() { fg_Need(__atomic_load_n(&m_c, __ATOMIC_ACQUIRE)); } // C [2.3.5]
	void f_21() { __atomic_store_n(&m_c, g_pRaw, __ATOMIC_RELEASE); } // W [2.3.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}what is given to it here may not{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}what is given to it here may not{{.*}}
};
void f_22() { CD Local; g_Plain.store(&Local); } // W(KEPT) [2.3.5] kept
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'Local'{{.*}}
void f_23() { CD Local; (void)g_Plain.exchange(&Local); } // W(KEPT) [2.3.5]
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'Local'{{.*}}
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	std::atomic<CMap *> mp_aPlain;
};
