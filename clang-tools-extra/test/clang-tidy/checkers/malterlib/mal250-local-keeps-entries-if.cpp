// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibKeepsEntriesIf(Condition) (R74): a container's function keeps the entries where the condition holds for the instantiation
// at hand, and is as one nobody declares where it doesn't. The framework's set operators keep an lvalue's entries and take an
// rvalue's. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
template <typename T> inline constexpr bool gc_bLValue = false;
template <typename T> inline constexpr bool gc_bLValue<T &> = true;
template <typename T> struct DMibEntryContainer(T) TCSetModel
{
	template <typename t_CSelf> DMibKeepsEntriesIf(gc_bLValue<t_CSelf>) TCSetModel operator - (this t_CSelf &&_Self, TCSetModel const &_Other);
	template <typename t_CSelf> TCSetModel operator & (this t_CSelf &&_Self, TCSetModel const &_Other);
	DMibKeepsEntriesIf(sizeof(T) == 4) void f_Sized();
	DMibKeepsEntriesIf(false) void f_Never();
	DMibKeepsEntriesIf(true) void f_Always();
	[[clang::annotate("malterlib-keeps-entries-if")]] void f_NoCondition(); // W a misuse
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'f_NoCondition' is declared DMibKeepsEntriesIf without one condition, which is a misuse: it credits nothing; give it one constant condition,{{.*}}
	template <typename t_CSelf> void f_Later(this t_CSelf &&_Self);
	void f_LaterPlain();
};
template <typename T> template <typename t_CSelf> DMibKeepsEntriesIf(gc_bLValue<t_CSelf>) void TCSetModel<T>::f_Later(this t_CSelf &&_Self) { } // W not where it is first declared
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'f_Later' is declared DMibKeepsEntriesIf here, but not where it is first declared, so nothing is credited; declare it so there [malterlib-ac{{.*}}
template <typename T> DMibKeepsEntriesIf(true) void TCSetModel<T>::f_LaterPlain() { } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'f_LaterPlain' is declared DMibKeepsEntriesIf here, but not where it is first declared, so nothing is credited; declare it so there [malterl{{.*}}
struct DMibEntryContainer(int) CNoTemplate { void f_Later(); DMibKeepsEntriesIf(true) void f_First(); int *m_p; };
DMibKeepsEntriesIf(true) void CNoTemplate::f_Later() { } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'f_Later' is declared DMibKeepsEntriesIf here, but not where it is first declared, so nothing is credited; declare it so there [malterlib-ac{{.*}}
void CNoTemplate::f_First() { } // C
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCSetModel<int> mp_S; DMibActorEntries(Destroy) TCSetModel<long long> mp_L;
	void f_1(TCSetModel<int> const &_X) { (void)(mp_S - _X); } // C an lvalue
	void f_2(TCSetModel<int> const &_X) { (void)(NMib::fg_Move(mp_S) - _X); } // W an rvalue
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'mp_S' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator-' here without the authority of those phases {{.*}}
	void f_3(TCSetModel<int> const &_X) { (void)(mp_S & _X); } // C missed: an operator with an explicit object that nobody declares, as on the head before
	DMibActorEntries(Destroy) CNoTemplate mp_N;
	void f_11() { mp_S.f_Later(); } // W only a later declaration has it
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_S' is declared to lose entries only in Destroy, but 'f_Later' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEn{{.*}}
	void f_12() { mp_S.f_LaterPlain(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_S' is declared to lose entries only in Destroy, but 'f_LaterPlain' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKe{{.*}}
	void f_13() { mp_N.f_Later(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_N' is declared to lose entries only in Destroy, but 'f_Later' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEn{{.*}}
	void f_14() { mp_N.f_First(); } // C
	void f_4() { mp_S.f_Sized(); } // C
	void f_5() { mp_L.f_Sized(); } // W another instantiation
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' is declared to lose entries only in Destroy, but 'f_Sized' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEn{{.*}}
	void f_6() { mp_S.f_Never(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_S' is declared to lose entries only in Destroy, but 'f_Never' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEn{{.*}}
	void f_7() { mp_S.f_Always(); } // C
	void f_8() { mp_S.f_NoCondition(); } // W it credits nothing
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_S' is declared to lose entries only in Destroy, but 'f_NoCondition' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibK{{.*}}
	DMibActorPhase(Destroy) void fp_9(TCSetModel<int> const &_X) { (void)(NMib::fg_Move(mp_S) - _X); mp_L.f_Sized(); } // C in the phase
};
