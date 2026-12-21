// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A function of an iterator or a view that isn't const and that nothing classifies needs authority, as one of the container does
// (R56, B9).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
template <typename t_CData> struct DMibEntryContainer(t_CData) TCRing
{
	struct DMibEntryIterator CIterator
	{
		t_CData &operator * () const;
		explicit operator bool () const;
		DMibKeepsEntries CIterator &operator ++ ();
		DMibKeepsEntries void f_Step();
		DMibRemovesEntries void f_Remove();
		void f_Poke();
		int f_Peek() const;
		t_CData *m_p;
	};
	struct CView { DMibGivesEntry CIterator f_GetIterator(); void f_Poke(); int f_Peek() const; TCRing &m_Ring; };
	DMibGivesEntry CIterator f_GetIterator();
	DMibGivesView CView f_View();
};
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCRing<int> mp_M;
	void f_1() { auto It = mp_M.f_GetIterator(); It.f_Poke(); } // W [5.4.8]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:47: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Poke' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEnt{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:47: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Poke' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEnt{{.*}}
	void f_2() { mp_M.f_GetIterator().f_Poke(); } // W [5.4.8] a temporary one
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:15: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Poke' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEnt{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:15: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Poke' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEnt{{.*}}
	void f_3() { auto View = mp_M.f_View(); View.f_Poke(); } // W [5.4.8] a view
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Poke' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEnt{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Poke' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEnt{{.*}}
	void f_4() { auto It = mp_M.f_GetIterator(); It.f_Remove(); } // W [5.4.8] declared to remove
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:47: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:47: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases o{{.*}}
	void f_11() { auto It = mp_M.f_GetIterator(); ++It; It.f_Step(); (void)It.f_Peek(); (void)*It; } // C [5.4.8]
	void f_12() { auto View = mp_M.f_View(); (void)View.f_Peek(); } // C [5.4.8]
	void f_13() { TCRing<int> Local; auto It = Local.f_GetIterator(); It.f_Poke(); } // C [5.3.9] own storage
	DMibActorPhase(Destroy) void fp_1() { auto It = mp_M.f_GetIterator(); It.f_Poke(); mp_M.f_View().f_Poke(); } // C [5.4.8]
};
