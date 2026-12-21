// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs -Wno-atomic-implicit-seq-cst
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs -Wno-atomic-implicit-seq-cst

// An atomic pointer is a pointer slot, and may be declared as one: `store` and the builtin stores are stores, `load` a load, an
// exchange a store whose result is a load of what it held (R56, B7).
#include "malterlib-actor-phase.h"
#include "mal250-pin-std.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CD { int m_V = 0; };
inline constexpr CD gc_D;
inline CD const *g_pRaw = nullptr;
void fg_Need(DMibStaticStorage CD const *_p);
struct CSlots
{
	DMibStaticStorage std::atomic<CD const *> m_a = nullptr; // C [2.3.5] a pointer slot, no misuse
	DMibStaticStorage CD const *_Atomic m_b = nullptr; // C [2.3.5]
	void f_1() { m_a.store(&gc_D); m_a.store(nullptr); } // C [2.3.5]
	void f_2() { m_b = &gc_D; } // C [2.3.5]
	void f_3() { fg_Need(m_a.load()); fg_Need(m_b); } // C [2.3.5]
	void f_4() { fg_Need(m_a.exchange(&gc_D)); } // C [2.3.5] what it held
	void f_21() { m_a.store(g_pRaw); } // W [2.3.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
	void f_22() { m_b = g_pRaw; } // W [2.3.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
	void f_24() { (void)m_a.exchange(g_pRaw); } // W [2.3.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
};
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	DMibActorEntries(Destroy) std::atomic<CMap *> mp_aDeclared; // C [2.3.5]
	void f_1() { mp_aDeclared.store(&mp_M); } // C [2.3.5]
	void f_22() { mp_aDeclared.load()->f_Clear(); } // W [2.3.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
};
