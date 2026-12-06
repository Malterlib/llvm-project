// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DEF %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Fix list 14 item 6, design (a) (Assignment 44 item 3; reviews/audit-sixth-2 part (B), its b1.cpp): the in-place credit of
// an entry kept across a closure given to a parameter declared DMibRunsGivenFunctionInPlace is denied when, anywhere in the
// whole definition (the function and every closure written in it), a non-const view of the Member is formed other than
// as the object of a const member function or of a lookup the rule takes for what it gives, or a non-const view of the
// actor object is given to anything but a member access on it or a closure written there. Each pair: P the plain twin
// (no closure), K the closure form. Marks: // W wrong, // C correct code (the audit's).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
inline void *operator new(__SIZE_TYPE__, void *_p) noexcept { return _p; }
namespace NB
{
	struct CE { int m_V = 0; };
	template <typename t_CValue> struct TCListBase { void f_ClearBase(); };
	template <typename t_CValue>
	struct TCList : TCListBase<t_CValue>
	{
		using value_type = t_CValue;
		t_CValue *f_Find(int _Key) { return fg_ModelResult<t_CValue *>(*this); }
		bool f_Remove(int _Key);
		void f_Clear();
		void f_Purge() const;
		CE *mp_pFirst = nullptr;
	};
	template <typename F> bool fg_Visit(int _X, DMibRunsGivenFunctionInPlace F &&_f) { if (_X) _f(_X); return _X != 0; }
	template <typename F, typename G> void fg_Visit2(int _X, DMibRunsGivenFunctionInPlace F &&_f, DMibRunsGivenFunctionInPlace G &&_g) { _f(_X); _g(_X); }
	template <typename T> void fg_Swap(T &, T &);
	void fg_ClearList(TCList<CE> &_L);
	struct CApp;
	void fg_ClearApp(CApp &_App);
	struct CRemover { TCList<CE> &m_L; int m_K; ~CRemover() { m_L.f_Remove(m_K); } int f_Key() const { return m_K; } };
	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCList<CE> mp_List;
		DMibActorEntriesOf(mp_List) CE *mp_pCurrent = nullptr;
		TCList<CE> mp_Other;
		// each pair: P the plain twin (no closure), K the closure form at a declared in-place callee
		void fP01(int _Key) { CE *p = mp_List.f_Find(_Key); auto &L = mp_List; L.f_Remove(_Key); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:74: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:74: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
		void fK01(int _Key) { CE *p = mp_List.f_Find(_Key); auto &L = mp_List; fg_Visit(_Key, [&](int) { L.f_Remove(_Key); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:100: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:132: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:100: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:132: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fP02(int _Key) { CE *p = mp_List.f_Find(_Key); auto *pL = &mp_List; pL->f_Clear(); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:76: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:76: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
		void fK02(int _Key) { CE *p = mp_List.f_Find(_Key); auto *pL = &mp_List; fg_Visit(_Key, [&](int) { pL->f_Clear(); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:102: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:131: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:102: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:131: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK02b(int _Key) { CE *p = mp_List.f_Find(_Key); auto *pL = &mp_List; pL->f_Clear(); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:77: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:132: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:77: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:132: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fP03(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.f_ClearBase(); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
		void fK03(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List.f_ClearBase(); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:118: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:118: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fP05(int _Key) { CE *p = mp_List.f_Find(_Key); fg_ClearApp(*this); mp_pCurrent = p; } // W
		void fK05(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fg_ClearApp(*this); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:115: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:115: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK06(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit2(_Key, [&](int) { mp_List.f_Remove(_Key); }, [&](int) { mp_pCurrent = p; }); } // W other closure at the same call
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:82: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:134: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:82: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:134: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK06b(int _Key) { CE *p = mp_List.f_Find(_Key); auto Rem = [&] { mp_List.f_Remove(_Key); }; fg_Visit(_Key, [&](int) { Rem(); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:73: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:147: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:73: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:147: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK06c(int _Key) { CE *p = mp_List.f_Find(_Key); auto Rem = [&] { mp_List.f_Remove(_Key); }; Rem(); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:73: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:147: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:73: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:147: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fP08(int _Key) { CE *p = mp_List.f_Find(_Key); fg_ClearList(mp_List); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
		void fK08(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fg_ClearList(mp_List); mp_pCurrent = p; }); } // W given to another function
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:118: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:118: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK08b(int _Key) { CE *p = mp_List.f_Find(_Key); fg_ClearList(mp_List); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:56: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:119: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:56: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:119: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK08c(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(CRemover{mp_List, _Key}.f_Key(), [&](int) { mp_pCurrent = p; }); } // W destructor of a temporary (runs after the call: correct?)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:73: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:123: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:73: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:123: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK08d(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { CRemover{mp_List, _Key}; mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:90: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:121: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:90: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:121: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fP11(int _Key) { CE *p = mp_List.f_Find(_Key); TCList<CE> Taken = fg_Move(mp_List); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:74: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:74: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
		void fK11(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { TCList<CE> Taken = fg_Move(mp_List); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:100: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:132: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:100: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:132: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fP12(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Swap(mp_List, mp_Other); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
		void fK12(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fg_Swap(mp_List, mp_Other); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:123: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:123: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK13(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List = {}; mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:109: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:109: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK14(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List = fg_Move(mp_Other); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:124: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:124: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK15(int _Key) { CE *p = mp_List.f_Find(_Key); CApp &rThis = *this; fg_Visit(_Key, [&](int) { rThis.mp_List.f_Remove(_Key); mp_pCurrent = p; }); } // W (known? through a reference to the actor)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:102: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:146: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:102: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:146: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fP17(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.mp_pFirst = nullptr; mp_pCurrent = p; } // W internals (N3: a data member of the collection written from outside it)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
		void fK17(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List.mp_pFirst = nullptr; mp_pCurrent = p; }); } // W (N3)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:124: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:124: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK18(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { [](TCList<CE> &L) { L.f_Clear(); }(mp_List); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:140: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:140: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fP18(int _Key) { CE *p = mp_List.f_Find(_Key); [](TCList<CE> &L) { L.f_Clear(); }(mp_List); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
		void fK19(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List.~TCList(); new (&mp_List) TCList<CE>(); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:105: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:143: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-5]]:105: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-6]]:143: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fP19(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.~TCList(); new (&mp_List) TCList<CE>(); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:79: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:79: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
		void fK20(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List.f_Purge(); mp_pCurrent = p; }); } // C? const that removes: trusted
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:114: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK21(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fg_Visit(_Key, [&](int) { mp_List.f_Remove(_Key); }); mp_pCurrent = p; }); } // W nested closure removes
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:107: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:149: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:107: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:149: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK22(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_pCurrent = p; mp_List.f_Remove(_Key); }); } // C? removal after the use
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:95: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:98: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:95: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:98: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
		void fK23(int _Key) { CE *p = mp_List.f_Find(_Key); for (int i = 0; i < 2; ++i) fg_Visit(_Key, [&](int) { mp_pCurrent = p; mp_List.f_Remove(_Key); }); } // W second iteration
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:123: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:126: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:123: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:126: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
		void fK24(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); fg_Visit(_Key, [&](int) { mp_List.f_Remove(_Key); }); } // C
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:95: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:128: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:95: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:128: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
		void fK25(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fg_ClearList(mp_Other); mp_pCurrent = p; }); } // C other list
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:119: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK26(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { g_I = p->m_V; mp_pCurrent = p; }); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:109: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK27(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { CE *q = mp_List.f_Find(_Key + 1); mp_pCurrent = q ? q : p; }); } // C lookup inside
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:129: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:129: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK27b(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { CE *q = mp_List.f_Find(_Key + 1); (void)q; mp_pCurrent = p; }); } // C lookup inside
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:139: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK27c(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_pCurrent = fg_B() ? p : p; }); } // C conditional of the same
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:96: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:96: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK27d(int _Key) { CE *p = mp_List.f_Find(_Key); CE *q = mp_List.f_Find(_Key + 1); fg_Visit(_Key, [&](int) { mp_pCurrent = fg_B() ? p : q; }); } // C
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:130: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:130: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fP27d(int _Key) { CE *p = mp_List.f_Find(_Key); CE *q = mp_List.f_Find(_Key + 1); mp_pCurrent = fg_B() ? p : q; } // C plain
		void fK28(int _Key) { CE *p = mp_List.f_Find(_Key); auto const &L = mp_List; fg_Visit(_Key, [&](int) { L.f_Purge(); mp_pCurrent = p; }); } // C const alias
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:133: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK29(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fg_ClearList(mp_Other); mp_Other.f_Clear(); mp_pCurrent = p; }); } // C other member
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:139: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		static bool fg_B();
		static inline int g_I = 0;
	};
}
