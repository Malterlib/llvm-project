// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 91 item 1: two defaults of silence replaced by the declaration on the other side of the boundary.
// (a) The entry credits that need the function not to give a changeable view of what they rely on (the in-place
// credit, a declared owner's iterator or handle, a range-for element): the actor or a holder keeps the annotation in
// its type, wherever the code it is given to has its body, unless that code is code no check verifies (declared in a
// system header, with a body or not, or a call through a pointer); the Member itself, given to a parameter, keeps it
// only when the parameter is declared DMibActorEntries; a reference to const is no view.
// (b) A bound actor call given to a free function: kept unless the parameter's declaration says it isn't (a reference
// or pointer to const not declared DMibKeepsArgument, a parameter declared DMibRunsGivenFunctionInPlace).
// Lines marked W must warn, C must stay clean.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "mal250-a91-system-library.h"

namespace NA91
{
	struct CE { int m_V = 0; };
	using CMap = NMib::NContainer::TCMap<int, CE>;
	template <typename F> void fg_Visit(DMibRunsGivenFunctionInPlace F &&_f) { _f(1); }
	struct CApp;
	struct CState
	{
		CState() = default;
		CState(CState const &) = delete;
		CState &operator = (CState const &) = delete;
		DMibActorEntries(Destroy) CMap m_Items;
		DMibActorEntriesOf(m_Items) CE *m_pCur = nullptr;
	};
	void fg_TakeMap(CMap &_Map) { (void)_Map; }
	void fg_ReadMap(CMap const &_Map) { (void)_Map; }
	void fg_TakeApp(CApp &_App);
	void fg_TakeState(CState &_State) { (void)_State; }

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Map;
		DMibActorEntriesOf(mp_Map) CE *mp_pCur = nullptr;
		CState mp_State;
		void f_Other() {}
		// The Member given to an undeclared parameter of a callee with a body: the credit is withdrawn.
		void a1(int _K) { CE *p = mp_Map.f_FindEqual(_K); fg_Visit([&](int) { fg_TakeMap(mp_Map); mp_pCur = p; }); } // W [switch R2 at the argument]
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_TakeMap', whose parameter '_Map', which doesn't declare it DMibActorEntries{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:103: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMib{{.*}}
		void a1c(int _K) { CE *p = mp_Map.f_FindEqual(_K); fg_Visit([&](int) { fg_ReadMap(mp_Map); mp_pCur = p; }); } // C a reference to const
		// The actor and a holder given to code the checks verify: the annotation is in the type.
		void a3(int _K) { CE *p = mp_Map.f_FindEqual(_K); fg_Visit([&](int) { fg_TakeApp(*this); f_Other(); mp_pCur = p; }); } // C
		void a3s(int _K) { CE *p = mp_State.m_Items.f_FindEqual(_K); fg_Visit([&](int) { fg_TakeState(mp_State); mp_State.m_pCur = p; }); } // C
		// Given to code no check verifies, with a body: withdrawn.
		void a4(int _K) { CE *p = mp_Map.f_FindEqual(_K); fg_Visit([&](int) { fg_SystemVisit(*this); mp_pCur = p; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMib{{.*}}
		void a4s(int _K) { CE *p = mp_State.m_Items.f_FindEqual(_K); fg_Visit([&](int) { fg_SystemVisit(mp_State); mp_State.m_pCur = p; }); } // W [switch R3 section 6: a holder passed on keeps its annotation; DMibActorEntriesOf's report stays]
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: 'm_pCur' is declared to point to an entry of 'm_Items' (DMib{{.*}}
		// Through a pointer to a function: nothing verifies what it runs.
		void a5(int _K, void (*_pCall)(CApp &)) { CE *p = mp_Map.f_FindEqual(_K); fg_Visit([&](int) { _pCall(*this); mp_pCur = p; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMib{{.*}}
	};
	void fg_TakeApp(CApp &_App) { (void)_App; }

	TCFuture<int> fg_Wait();
	struct CPlain { int m_X = 0; };
	inline CPlain g_Plain;
	DMibStaticStorage inline CPlain const *g_pAnnotated = &g_Plain;
	struct CDoer : CActor
	{
		TCFuture<int> f_Do(DMibStaticStorage CPlain const *_p) { co_await fg_Wait(); co_return _p->m_X; }
	};
	template <typename T> void fg_ByValue(T _v);
	template <typename T> void fg_ByRvalue(T &&_v);
	template <typename T> void fg_ByConst(T const &_v);
	template <typename T> void fg_ByConstKept(DMibKeepsArgument T const &_v);
	template <typename T> void fg_RunsInPlace(DMibRunsGivenFunctionInPlace T _v);
	void b1(TCActor<CDoer> _Doer) { fg_ByValue(_Doer(&CDoer::f_Do, &g_Plain)); } // W by value: can keep it
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	void b2(TCActor<CDoer> _Doer) { fg_ByRvalue(_Doer(&CDoer::f_Do, &g_Plain)); } // W a forwarding reference: can keep it
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	void b3(TCActor<CDoer> _Doer) { fg_ByConst(_Doer(&CDoer::f_Do, &g_Plain)); } // C a reference to const keeps nothing (the axiom)
	void b4(TCActor<CDoer> _Doer) { fg_ByConstKept(_Doer(&CDoer::f_Do, &g_Plain)); } // W declared to keep it
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	void b5(TCActor<CDoer> _Doer) { fg_RunsInPlace(_Doer(&CDoer::f_Do, &g_Plain)); } // C declared to run it during the call
	void b6(TCActor<CDoer> _Doer) { fg_ByValue(_Doer(&CDoer::f_Do, g_pAnnotated)); } // C an lvalue naming an annotated declaration
	TCFuture<int> b7(TCActor<CDoer> _Doer) { co_return co_await fg_Move(_Doer(&CDoer::f_Do, &g_Plain)); } // C a move gives it back to the await
}
