// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The credit of DMibRunsGivenFunctionInPlace in the entries rule and removals from the Member (fix list 11 item 4), by
// how the Member is named: a call of a non-const member function of the Member through a pointer to the actor, and
// the Member given to the callee by a reference or a pointer to non-const (the callee gets its address), withdraw the
// credit as the plain spelling does; given by a reference to const, a const member function, a const visitor and a
// second lookup keep it. `// W` wrong, `// C` correct.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
namespace NV
{
	struct CE { int m_V = 0; };
	template <typename t_CValue>
	struct TCList
	{
		using value_type = t_CValue;
		t_CValue *f_Find(int _Key) { return fg_ModelResult<t_CValue *>(*this); }
		bool f_Remove(int _Key);
		void f_Compact();
		int f_Count() const;
		template <typename F> void f_ForEach(DMibRunsGivenFunctionInPlace F &&_f) const;
	};
	template <typename F> bool fg_Visit(int _X, DMibRunsGivenFunctionInPlace F &&_f) { if (_X) _f(_X); return _X != 0; }
	template <typename F> bool fg_VisitL(TCList<CE> &_L, DMibRunsGivenFunctionInPlace F &&_f) { _f(1); return true; }
	template <typename F> bool fg_VisitLC(TCList<CE> const &_L, DMibRunsGivenFunctionInPlace F &&_f) { _f(1); return true; }
	template <typename F> bool fg_VisitP(TCList<CE> *_pL, DMibRunsGivenFunctionInPlace F &&_f) { _f(1); return true; }
	template <typename L, typename F> void fg_VisitList(L &_List, DMibRunsGivenFunctionInPlace F &&_f) { _List.f_Compact(); _f(1); }
	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCList<CE> mp_List;
		DMibActorEntriesOf(mp_List) CE *mp_pCurrent = nullptr;
		void f_ThisArrow(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { this->mp_List.f_Compact(); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:88: warning: 'mp_List' is given away here, to 'f_Compact', where the chec{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:88: warning: 'mp_List' is given away here, to 'f_Compact', where the chec{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:129: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:129: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void f_ThisPointer(int _Key) { CE *p = mp_List.f_Find(_Key); CApp *pThis = this; fg_Visit(_Key, [&](int) { pThis->mp_List.f_Compact(); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:110: warning: 'mp_List' is given away here, to 'f_Compact', where the chec{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:110: warning: 'mp_List' is given away here, to 'f_Compact', where the chec{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:152: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:152: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void f_GivenReference(int _Key) { CE *p = mp_List.f_Find(_Key); fg_VisitL(mp_List, [&](int) { mp_pCurrent = p; }); } // W (and a phase report)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:67: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:111: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:67: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:111: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void f_GivenPointer(int _Key) { CE *p = mp_List.f_Find(_Key); fg_VisitP(&mp_List, [&](int) { mp_pCurrent = p; }); } // W (and a phase report)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:75: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:110: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:75: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:110: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void f_GivenTemplate(int _Key) { CE *p = mp_List.f_Find(_Key); fg_VisitList(mp_List, [&](int) { mp_pCurrent = p; }); } // W (and a phase report)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:113: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:66: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:113: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void f_GivenConst(int _Key) { CE *p = mp_List.f_Find(_Key); fg_VisitLC(mp_List, [&](int) { mp_pCurrent = p; }); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:108: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void f_ConstCall(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { (void)mp_List.f_Count(); mp_pCurrent = p; }); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:127: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void f_ConstVisitor(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.f_ForEach([&](CE &) { mp_pCurrent = p; }); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:109: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void f_SecondLookup(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_pCurrent = mp_List.f_Find(_Key + 1); mp_pCurrent = p; }); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:145: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
	};
}
