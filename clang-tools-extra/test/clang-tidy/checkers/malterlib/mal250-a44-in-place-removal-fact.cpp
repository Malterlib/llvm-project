// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DEF %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Fix list 14 item 6, design (a) (Assignment 44 item 3; reviews/audit-sixth-2 part (B), its b1.cpp): the in-place credit of
// an entry kept across a closure given to a parameter declared DMibRunsGivenFunctionInPlace is denied when, anywhere in the
// whole definition (the function and every closure written in it), a non-const view of the Member is formed other than
// as the object of a const member function or of a lookup the rule takes for what it gives, or a non-const view of the
// actor object is given to anything but a member access on it or a closure written there. Each pair: P the plain twin
// (no closure), K the closure form. Marks: // W wrong, // C correct code (the audit's).
// Assignment 48 item 3 (design-entries-3 §3): that condition is deleted; the new engine's entries reports of these lines
// are gone (DEF), each removal is the phase rule's report on its line (fK05: the owned callee's body, in its own unit).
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
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:74: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		void fK01(int _Key) { CE *p = mp_List.f_Find(_Key); auto &L = mp_List; fg_Visit(_Key, [&](int) { L.f_Remove(_Key); mp_pCurrent = p; }); } // W
// (Assignment 77, F1b: the reference captured is followed into the closure's body, no hand-out at the capture (:90
// before); the body's removal is the report.)
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:100: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		void fP02(int _Key) { CE *p = mp_List.f_Find(_Key); auto *pL = &mp_List; pL->f_Clear(); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:76: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void fK02(int _Key) { CE *p = mp_List.f_Find(_Key); auto *pL = &mp_List; fg_Visit(_Key, [&](int) { pL->f_Clear(); mp_pCurrent = p; }); } // W [impl85 R3 D2: a never repointed pointer captured by reference by a closure in place is that name]
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:102: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
// (Assignment 79, the eighth review's F1: the pointer captured by reference is followed into the closure's body, as fK01's
// reference; no hand-out at the capture (:92 before); the body's removal is the report.)
		void fK02b(int _Key) { CE *p = mp_List.f_Find(_Key); auto *pL = &mp_List; pL->f_Clear(); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:77: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void fP03(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.f_ClearBase(); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_ClearBase' here without the authority of those phases on its own object (names rule N1a)
		void fK03(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List.f_ClearBase(); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_ClearBase' here without the authority of those phases on its own object (names rule N1a)
		void fP05(int _Key) { CE *p = mp_List.f_Find(_Key); fg_ClearApp(*this); mp_pCurrent = p; } // W
		void fK05(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fg_ClearApp(*this); mp_pCurrent = p; }); } // W
		void fK06(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit2(_Key, [&](int) { mp_List.f_Remove(_Key); }, [&](int) { mp_pCurrent = p; }); } // W other closure at the same call
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:82: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		void fK06b(int _Key) { CE *p = mp_List.f_Find(_Key); auto Rem = [&] { mp_List.f_Remove(_Key); }; fg_Visit(_Key, [&](int) { Rem(); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:73: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		void fK06c(int _Key) { CE *p = mp_List.f_Find(_Key); auto Rem = [&] { mp_List.f_Remove(_Key); }; Rem(); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:73: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		void fP08(int _Key) { CE *p = mp_List.f_Find(_Key); fg_ClearList(mp_List); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:68: warning: 'mp_List' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_ClearList', whose parameter '_L', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void fK08(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fg_ClearList(mp_List); mp_pCurrent = p; }); } // W given to another function
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:94: warning: 'mp_List' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_ClearList', whose parameter '_L', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:118: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK08b(int _Key) { CE *p = mp_List.f_Find(_Key); fg_ClearList(mp_List); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:69: warning: 'mp_List' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_ClearList', whose parameter '_L', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:119: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK08c(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(CRemover{mp_List, _Key}.f_Key(), [&](int) { mp_pCurrent = p; }); } // W destructor of a temporary (runs after the call: correct?)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:74: warning: 'mp_List' is declared to lose entries only in Destroy, but it is stored here into the member 'm_L', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void fK08d(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { CRemover{mp_List, _Key}; mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:91: warning: 'mp_List' is declared to lose entries only in Destroy, but it is stored here into the member 'm_L', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void fP11(int _Key) { CE *p = mp_List.f_Find(_Key); TCList<CE> Taken = fg_Move(mp_List); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:74: warning: 'mp_List' is declared to lose entries only in Destroy, but it is moved from here without the authority of those phases on its own object (names rule N1e)
		void fK11(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { TCList<CE> Taken = fg_Move(mp_List); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:100: warning: 'mp_List' is declared to lose entries only in Destroy, but it is moved from here without the authority of those phases on its own object (names rule N1e)
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:132: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fP12(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Swap(mp_List, mp_Other); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but it is swapped here without the authority of those phases on its own object (names rule N1e)
		void fK12(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fg_Swap(mp_List, mp_Other); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but it is swapped here without the authority of those phases on its own object (names rule N1e)
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:123: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK13(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List = {}; mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but it is assigned here without the authority of those phases on its own object (names rule N1e)
		void fK14(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List = fg_Move(mp_Other); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but it is assigned here without the authority of those phases on its own object (names rule N1e)
		void fK15(int _Key) { CE *p = mp_List.f_Find(_Key); CApp &rThis = *this; fg_Visit(_Key, [&](int) { rThis.mp_List.f_Remove(_Key); mp_pCurrent = p; }); } // W (known? through a reference to the actor)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:102: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		void fP17(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.mp_pFirst = nullptr; mp_pCurrent = p; } // W internals (N3: a data member of the collection written from outside it)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
		void fK17(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List.mp_pFirst = nullptr; mp_pCurrent = p; }); } // W (N3)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
		void fK18(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { [](TCList<CE> &L) { L.f_Clear(); }(mp_List); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:101: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:140: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
// (The report in the other function of the line, the closure or its maker: a closure is a function of its own.)
		void fP18(int _Key) { CE *p = mp_List.f_Find(_Key); [](TCList<CE> &L) { L.f_Clear(); }(mp_List); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:75: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
// (The report in the other function of the line, the closure or its maker: a closure is a function of its own.)
		void fK19(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List.~TCList(); new (&mp_List) TCList<CE>(); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:81: warning: 'mp_List' is declared to lose entries only in Destroy, but it is ended here without the authority of those phases on its own object (names rule N1e)
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:105: warning: 'mp_List' is declared to lose entries only in Destroy, but it is converted here (BitCast) (names rule N1f)
		void fP19(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.~TCList(); new (&mp_List) TCList<CE>(); mp_pCurrent = p; } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: 'mp_List' is declared to lose entries only in Destroy, but it is ended here without the authority of those phases on its own object (names rule N1e)
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:79: warning: 'mp_List' is declared to lose entries only in Destroy, but it is converted here (BitCast) (names rule N1f)
		void fK20(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List.f_Purge(); mp_pCurrent = p; }); } // C? const that removes: trusted
		void fK21(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fg_Visit(_Key, [&](int) { mp_List.f_Remove(_Key); }); mp_pCurrent = p; }); } // W nested closure removes
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:107: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		void fK22(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_pCurrent = p; mp_List.f_Remove(_Key); }); } // C? removal after the use
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:98: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		void fK23(int _Key) { CE *p = mp_List.f_Find(_Key); for (int i = 0; i < 2; ++i) fg_Visit(_Key, [&](int) { mp_pCurrent = p; mp_List.f_Remove(_Key); }); } // W second iteration
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:126: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		void fK24(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); fg_Visit(_Key, [&](int) { mp_List.f_Remove(_Key); }); } // C
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:128: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		void fK25(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fg_ClearList(mp_Other); mp_pCurrent = p; }); } // C other list
		void fK26(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { g_I = p->m_V; mp_pCurrent = p; }); } // C
		void fK27(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { CE *q = mp_List.f_Find(_Key + 1); mp_pCurrent = q ? q : p; }); } // C lookup inside
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:129: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK27b(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { CE *q = mp_List.f_Find(_Key + 1); (void)q; mp_pCurrent = p; }); } // C lookup inside
		void fK27c(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_pCurrent = fg_B() ? p : p; }); } // C conditional of the same
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:96: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fK27d(int _Key) { CE *p = mp_List.f_Find(_Key); CE *q = mp_List.f_Find(_Key + 1); fg_Visit(_Key, [&](int) { mp_pCurrent = fg_B() ? p : q; }); } // C
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:130: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' {{.*}}
		void fP27d(int _Key) { CE *p = mp_List.f_Find(_Key); CE *q = mp_List.f_Find(_Key + 1); mp_pCurrent = fg_B() ? p : q; } // C plain
		void fK28(int _Key) { CE *p = mp_List.f_Find(_Key); auto const &L = mp_List; fg_Visit(_Key, [&](int) { L.f_Purge(); mp_pCurrent = p; }); } // C const alias
		void fK29(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fg_ClearList(mp_Other); mp_Other.f_Clear(); mp_pCurrent = p; }); } // C other member
		static bool fg_B();
		static inline int g_I = 0;
	};
}
