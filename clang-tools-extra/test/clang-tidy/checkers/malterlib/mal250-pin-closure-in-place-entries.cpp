// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The same for DMibActorEntriesOf and DMibSetInConstructor: a tracked local, a parameter, a result and an init capture of a
// closure in place are what they are in the body that makes it (R28, R32, R39, R40).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
struct CE { int m_V = 0; };
using CMap = NMib::NContainer::TCMap<int, CE>;
template <typename tf_F> void fg_InPlace(DMibRunsGivenFunctionInPlace tf_F &&_f) { _f(); }
template <typename tf_F> void fg_Later(tf_F _f) { (void)_f; }
int fg_Read(int const &_n);
inline CE g_Other;
struct CApp : NMib::NConcurrency::CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	DMibActorEntriesOf(mp_M) CE *mp_p = nullptr;
	CMap mp_Else;
	void f_1() { CE *p = mp_M.f_FindEqual(1); [&] { (void)p->m_V; }(); mp_p = p; } // C [2.1.5]
	void f_2() { CE *p = mp_M.f_FindEqual(1); [&] { mp_p = p; }(); } // C [3.3.1] stored in the body
	void f_3() { CE *p = nullptr; [&] { p = mp_M.f_FindEqual(1); }(); mp_p = p; } // C [2.1.5]
	void f_6() { [&, p = mp_M.f_FindEqual(1)] { mp_p = p; }(); } // C [3.3.2]
	void f_7() { CE *p = mp_M.f_FindEqual(1); CE *const &r = p; mp_p = r; } // C [2.2.1]
	void f_8() { CE *p = nullptr; if (mp_Else.f_FindEqual(1)) p = &*mp_M.f_FindEqual(2); mp_p = p; } // C [6.2.2] null or an entry on each way
	void f_9() { CE *p = mp_M.f_FindEqual(1); fg_InPlace([&] { mp_p = p; }); } // C [3.2.4]
	void f_21() { CE *p = mp_M.f_FindEqual(1); [&] { p = &g_Other; }(); mp_p = p; } // W [2.1.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:77: warning: 'mp_p' is declared to point to an entry of 'mp_M' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an entry o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:77: warning: 'mp_p' is declared to point to an entry of 'mp_M' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an entry o{{.*}}
	void f_22() { auto f = [&](CE *_p) { mp_p = _p; }; f(mp_M.f_FindEqual(1)); f(&g_Other); } // W [3.3.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:46: warning: 'mp_p' is declared to point to an entry of 'mp_M' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an entry o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:46: warning: 'mp_p' is declared to point to an entry of 'mp_M' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an entry o{{.*}}
	void f_24() { CE *p = mp_M.f_FindEqual(1); fg_Later([&] { p = &g_Other; }); mp_p = p; } // W [2.1.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:85: warning: 'mp_p' is declared to point to an entry of 'mp_M' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an entry o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:55: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:85: warning: 'mp_p' is declared to point to an entry of 'mp_M' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an entry o{{.*}}
};
struct CMade : CActor
{
	DMibSetInConstructor int m_M = 0;
	int m_Other = 0;
	CMade() { auto f = [](int *_p) { *_p = 1; }; f(&m_M); } // C [6.3.3] a change in the constructor
	void f_21() { int *p = &m_M; [&] { *p = 1; }(); } // W [6.3.1]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_21', or given where it can be; c{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_21', or given where it can be; c{{.*}}
	void f_22() { auto f = [](int *_p) { *_p = 1; }; f(&m_Other); f(&m_M); } // W [3.3.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in a lambda in 'f_22', or given where {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in a lambda in 'f_22', or given where {{.*}}
	void f_23() { auto f = [&]() -> int & { return m_M; }; f() = 1; } // W [3.3.4]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_23', or given where it can be; c{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_23', or given where it can be; c{{.*}}
	void f_24() { [p = &m_M] { *p = 1; }(); } // W [3.3.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_24', or given where it can be; c{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f_24', or given where it can be; c{{.*}}
};
