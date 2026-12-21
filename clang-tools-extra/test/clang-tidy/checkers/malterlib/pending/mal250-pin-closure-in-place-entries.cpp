// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
	void f_4() { auto f = [&](CE *_p) { mp_p = _p; }; f(mp_M.f_FindEqual(1)); f(nullptr); } // C [3.3.3]
	void f_5() { auto f = [&] { return mp_M.f_FindEqual(1); }; mp_p = f(); } // C [3.3.4]
	void f_23() { auto f = [&] { return mp_Else.f_FindEqual(1); }; mp_p = f(); } // W [3.3.4]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:72: warning: 'mp_p' is declared to point to an entry of 'mp_M' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an entry o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_p{{.*}}
};
struct CMade : CActor
{
	DMibSetInConstructor int m_M = 0;
	int m_Other = 0;
	void f_1() { int *p = &m_M; [&] { (void)fg_Read(*p); }(); } // C [6.3.2]
	void f_2() { auto f = [](int *_p) { return *_p; }; (void)f(&m_M); } // C [3.3.3] only read through the parameter
	void f_3() { auto f = [&] { return &m_M; }; (void)fg_Read(*f()); } // C [3.3.4]
	void f_4() { [p = &m_M] { (void)fg_Read(*p); }(); } // C [3.3.2]
	CMade(int) { auto f = [&]() -> int & { return m_M; }; f() = 1; } // C [6.3.3]
};
