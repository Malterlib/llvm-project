// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibActorEntryCleared (section 7): what counts as clearing (a chained null assignment, null after a value nothing read), what
// lies between without disturbing (an owner's access, an iterator's own functions: R23), a removal in a closure that is lowered where it runs, which is
// judged by what lies around each run, and the test against the removed entry, which says nothing once the entry's variable is pointed elsewhere. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CEnt { int m_i; };
using CList = NMib::NContainer::TCMap<int, CEnt>;
void fg_Other();
#define DMibRunsGivenFunctionInPlace [[clang::annotate("malterlib-runs-given-function-in-place")]]
template <typename tf_FFunction> void fg_InPlace(DMibRunsGivenFunctionInPlace tf_FFunction const &_f);
template <typename T> struct TCUniquePointer { T *m_p; T &operator * () const; T *operator -> () const; };
struct CIn { CIn(CIn const &) = delete; CIn &operator = (CIn const &) = delete; CList m_L; DMibActorEntryCleared(m_L) CEnt *m_p = nullptr; };
struct CApp : CPhaseActor
{
	CList mp_L; DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; TCUniquePointer<CIn> mp_pIn;
	CList mp_T; DMibActorEntryCleared(mp_T) CEnt *mp_pOne = nullptr; DMibActorEntryCleared(mp_T) CEnt *mp_pTwo = nullptr;
	void f_1() { mp_pIn->m_p = nullptr; mp_L.f_Remove(1); mp_p = nullptr; } // C
	void f_2() { mp_p = nullptr; [&] { mp_L.f_Remove(1); }(); } // C
	void f_3() { mp_pIn->m_p = nullptr; mp_pIn->m_L.f_Remove(1); } // C
	void f_4() { mp_L.f_Remove(1); mp_p = mp_L.f_FindEqual(2); mp_p = nullptr; } // C
	void f_5() { for (auto It = mp_L.f_GetIterator(); It; ) It.f_Remove(); mp_p = nullptr; } // C
	void f_6() { mp_p = mp_L.f_FindEqual(1); mp_L.f_Remove(1); } // W not null
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_7() { mp_p = nullptr; [&] { fg_Other(); mp_L.f_Remove(1); }(); } // W a call in it can set it
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_8() { mp_L.f_Remove(1); mp_p = mp_L.f_FindEqual(2); } // W never cleared
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_9() { mp_L.f_Remove(1); (void)mp_p->m_i; mp_p = nullptr; } // W read before
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_10() { for (auto It = mp_L.f_GetIterator(); It; ) It.f_Remove(); fg_Other(); mp_p = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_11() { auto *e = mp_L.f_FindEqual(1); if (e == mp_p) mp_p = nullptr; mp_L.f_Remove(e); } // C the test of it
	void f_12() { auto *e = mp_L.f_FindEqual(1); if (e == mp_p) mp_p = nullptr; e = mp_L.f_FindEqual(2); mp_L.f_Remove(e); } // W of another
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_13() { auto *e = mp_L.f_FindEqual(1); mp_L.f_Remove(e); if (e == mp_p) mp_p = nullptr; } // C
	void f_14() { auto *e = mp_L.f_FindEqual(1); mp_L.f_Remove(e); e = mp_L.f_FindEqual(2); if (e == mp_p) mp_p = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_15(bool _b) { auto *e = mp_L.f_FindEqual(1); if (e == mp_p) mp_p = nullptr; if (_b) e = mp_L.f_FindEqual(2); mp_L.f_Remove(e); } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_19() { mp_T.f_Remove(1); mp_pOne = mp_T.f_FindEqual(2); mp_pOne = nullptr; mp_pTwo = nullptr; } // C
	void f_20() { mp_T.f_Remove(1); mp_pOne = mp_pTwo; mp_pOne = nullptr; mp_pTwo = nullptr; } // W the other is read
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_T' loses an entry here, but 'mp_pTwo', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_17() { mp_pTwo = mp_pOne = nullptr; mp_T.f_Remove(1); } // C one null assigned through both
	void f_18() { mp_pTwo = mp_pOne = mp_T.f_FindEqual(2); mp_T.f_Remove(1); } // W not null
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'mp_T' loses an entry here, but 'mp_pOne', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:57: warning: 'mp_T' loses an entry here, but 'mp_pTwo', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_40() { mp_pOne = nullptr; mp_pTwo = mp_T.f_FindEqual(2); mp_T.f_Remove(1); mp_pTwo = nullptr; } // W between a clearing and the removal only null (R82 Q74)
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'mp_T' loses an entry here, but 'mp_pOne', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_41() { mp_pOne = nullptr; mp_pTwo = nullptr; mp_T.f_Remove(1); } // C
	void f_21() { auto l = [&] { mp_L.f_Remove(1); }; mp_p = nullptr; l(); } // C cleared before its one call
	void f_22() { auto l = [&] { mp_L.f_Remove(1); }; l(); mp_p = nullptr; } // C after it
	void f_23() { auto l = [&] { mp_L.f_Remove(1); }; mp_p = nullptr; l(); mp_p = mp_L.f_FindEqual(2); l(); } // W the second call
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_24() { auto l = [&] { mp_L.f_Remove(1); }; l(); fg_Other(); mp_p = nullptr; } // W read between
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_25() { auto l = [&] { mp_L.f_Remove(1); fg_Other(); }; l(); mp_p = nullptr; } // W read in it
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_26(bool _b) { auto l = [&] { mp_L.f_Remove(1); }; if (_b) mp_p = nullptr; l(); } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_27() { auto l = [&] { mp_L.f_Remove(1); }; mp_p = nullptr; l(); mp_p = mp_L.f_FindEqual(2); fg_InPlace(l); } // W run there too
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_28(CApp *_pOther) { auto l = [&] { _pOther->mp_L.f_Remove(1); }; mp_p = nullptr; l(); } // W another object's
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_16() { auto l = [this] { mp_p = mp_L.f_FindEqual(1); }; mp_p = nullptr; l(); mp_L.f_Remove(1); } // W the closure sets it
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
// Two pointers of one collection.
namespace NMore
{
bool fg_B(); void fg_O(); inline int g_n; void fg_Use(CEnt *_p); void fg_Look(CEnt const *_p);
template <typename T> struct TCUniquePointer { T *m_p; T &operator * () const; T *operator -> () const; T *f_Get() const; }; template <typename T> struct TCMade { T *m_p; T *operator -> () const; T *f_Make(); };
struct CIn { CIn(CIn const &) = delete; CIn &operator = (CIn const &) = delete; CList m_L; DMibActorEntryCleared(m_L) CEnt *m_p = nullptr; CEnt *m_pOther = nullptr; };
template <typename F> void fg_In(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } template <typename F> void fg_Late(F &&_f);
struct CApp : CPhaseActor { CList mp_L; DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; DMibActorEntryCleared(mp_L) CEnt *mp_q = nullptr; CEnt *mp_o = nullptr; TCUniquePointer<CIn> mp_pIn; TCMade<CIn> mp_pM; TCFunction<void ()> mp_f;
	void a1() { mp_L.f_Remove(1); int n = mp_p ? 1 : 0; (void)n; mp_p = mp_q = nullptr; } // W a test whose value is used is a read (R285)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void a2() { mp_L.f_Remove(1); mp_o = mp_p; mp_p = mp_q = nullptr; } // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:14: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void a3() { mp_p = mp_o = nullptr; mp_q = nullptr; mp_L.f_Remove(1); } // W known false: what another member gives isn't told null
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_p' is declared to point to an entry of 'mp_L' and to be cleared with it (DMibActorEntryCleared), but what is given to it here may not be one, or was looked up before a suspension, during which 'mp_L' can have lost it; give it only an entry of 'mp_L' looked up since the last suspension, or null
	void a4() { mp_p = mp_o; mp_q = nullptr; mp_L.f_Remove(1); } // W not null
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_p' is declared to point to an entry of 'mp_L' and to be cleared with it (DMibActorEntryCleared), but what is given to it here may not be one, or was looked up before a suspension, during which 'mp_L' can have lost it; give it only an entry of 'mp_L' looked up since the last suspension, or null
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void a5() { mp_o = nullptr; mp_p = mp_o; mp_q = nullptr; mp_L.f_Remove(1); } // W known false: as a3
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_p' is declared to point to an entry of 'mp_L' and to be cleared with it (DMibActorEntryCleared), but what is given to it here may not be one, or was looked up before a suspension, during which 'mp_L' can have lost it; give it only an entry of 'mp_L' looked up since the last suspension, or null
	void a6() { mp_o = nullptr; fg_O(); mp_p = mp_o; mp_q = nullptr; mp_L.f_Remove(1); } // W set between
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'mp_p' is declared to point to an entry of 'mp_L' and to be cleared with it (DMibActorEntryCleared), but what is given to it here may not be one, or was looked up before a suspension, during which 'mp_L' can have lost it; give it only an entry of 'mp_L' looked up since the last suspension, or null
// CHECK-MESSAGES: :[[@LINE-2]]:67: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void a7() { mp_p = mp_q = mp_L.f_FindEqual(1); mp_L.f_Remove(1); mp_p = mp_q; mp_q = nullptr; } // W the last isn't null
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void a8() { mp_L.f_Remove(1); mp_p = mp_L.f_FindEqual(2); fg_Look(mp_p); mp_p = nullptr; mp_q = nullptr; } // W mp_q read by a call between
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:14: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void a9() { mp_L.f_Remove(1); if (fg_B()) mp_p = mp_L.f_FindEqual(2); mp_p = nullptr; mp_q = nullptr; } // W a call between
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:14: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b1() { mp_pIn->m_p = nullptr; mp_pIn->m_L.f_Remove(1); } // C
	void b2() { mp_pIn->m_p = nullptr; (*mp_pIn).m_L.f_Remove(1); } // C
	void b3() { mp_pIn->m_p = nullptr; mp_pM.f_Make(); mp_pIn->m_L.f_Remove(1); } // W a written function
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b4() { mp_pIn->m_p = nullptr; mp_pM->m_L.f_Remove(1); } // W another object
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b5() { mp_pIn->m_p = nullptr; mp_pIn.f_Get()->m_L.f_Remove(1); } // W another access isn't followed
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b6() { for (auto It = mp_L.f_GetIterator(); It; ++It) It.f_Remove(); mp_p = nullptr; mp_q = nullptr; } // C
	void b7() { for (auto It = mp_L.f_GetIterator(); It; ++It) { fg_Look(&*It); It.f_Remove(); } mp_p = nullptr; mp_q = nullptr; } // W a call between
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b8() { for (auto It = mp_L.f_GetIterator(); It; ++It) { It.f_Remove(); fg_Use(mp_p); } mp_p = nullptr; mp_q = nullptr; } // W used in the loop
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c1() { auto l = [&] { mp_L.f_Remove(1); }; mp_p = mp_q = nullptr; l(); l(); } // C twice
	void c2() { auto l = [&] { mp_L.f_Remove(1); }; mp_p = mp_q = nullptr; l(); mp_p = mp_L.f_FindEqual(1); l(); } // W the second
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c3() { auto l = [&] { mp_L.f_Remove(1); }; auto m = [&] { l(); }; mp_p = mp_q = nullptr; m(); } // C through another
	void c4() { auto l = [&] { mp_L.f_Remove(1); }; auto m = [&] { l(); }; m(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c5() { auto l = [&] { mp_L.f_Remove(1); }; mp_p = mp_q = nullptr; fg_In(l); } // W known false: given to what runs it
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c6() { auto l = [&] { mp_L.f_Remove(1); }; fg_In(l); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c7() { auto l = [&] { mp_L.f_Remove(1); }; mp_p = mp_q = nullptr; fg_Late(l); } // W run at any time
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c8() { auto l = [&] { mp_L.f_Remove(1); }; mp_p = mp_q = nullptr; l(); mp_f = l; } // W kept too
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c9() { mp_p = mp_q = nullptr; mp_f = [this] { mp_L.f_Remove(1); }; } // W later
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void d1() { auto l = [&](int i) { mp_L.f_Remove(i); if (i) l2(); }; mp_p = mp_q = nullptr; l(1); } void l2(); // C a call after the removal, of a pointer that is null
	void d2() { auto l = [&](auto i) { mp_L.f_Remove(i); }; mp_p = mp_q = nullptr; l(1); l(2u); } // C generic
	void d3() { auto l = [&](auto i) { mp_L.f_Remove(i); }; l(1); mp_p = mp_q = nullptr; l(2u); } // C cleared between
	void d4() { auto l = [&](auto i) { mp_L.f_Remove(i); }; mp_p = mp_q = nullptr; l(1); mp_p = mp_L.f_FindEqual(2); l(2u); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void d5() { static auto l = [this] { mp_L.f_Remove(1); }; mp_p = mp_q = nullptr; l(); } // W a static one
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void d6() { auto l = [&] { mp_L.f_Remove(1); }; auto &r = l; mp_p = mp_q = nullptr; r(); } // W known false: by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void d7(bool _b) { auto l = [&] { mp_L.f_Remove(1); }; if (_b) { mp_p = mp_q = nullptr; l(); } else l(); } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void d8() { auto l = [&](CList &_l) { _l.f_Remove(1); }; mp_p = mp_q = nullptr; l(mp_L); } // C given
	void d9() { auto l = [&](CList &_l) { _l.f_Remove(1); }; l(mp_L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void e1() { auto l = [&] { return [&] { mp_L.f_Remove(1); }; }; mp_p = mp_q = nullptr; l()(); } // C given back and called
	void e2() { auto l = [&] { return [&] { mp_L.f_Remove(1); }; }; l()(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
void f1(CApp &_a) { auto l = [&] { _a.mp_L.f_Remove(1); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
void f2(CApp &_a) { auto l = [&] { _a.mp_L.f_Remove(1); }; _a.mp_p = _a.mp_q = nullptr; l(); } // W known false: only of the pointer given what the other holds
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'mp_p' is declared to point to an entry of 'mp_L' and to be cleared with it (DMibActorEntryCleared), but what is given to it here may not be one, or was looked up before a suspension, during which 'mp_L' can have lost it; give it only an entry of 'mp_L' looked up since the last suspension, or null
void f3(CApp &_a, CApp &_b) { auto l = [&] { _a.mp_L.f_Remove(1); }; _b.mp_p = _b.mp_q = nullptr; l(); } // W another's
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-3]]:80: warning: 'mp_p' is declared to point to an entry of 'mp_L' and to be cleared with it (DMibActorEntryCleared), but what is given to it here may not be one, or was looked up before a suspension, during which 'mp_L' can have lost it; give it only an entry of 'mp_L' looked up since the last suspension, or null
template <typename T> void f4(T &_a) { auto l = [&] { _a.mp_L.f_Remove(1); }; l(); } template void f4(CApp &); // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'mp_L' loses an entry here, but 'mp_q', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
template <typename T> void f5(T &_a) { auto l = [&] { _a.mp_L.f_Remove(1); }; _a.mp_p = _a.mp_q = nullptr; l(); } template void f5(CApp &); // W known false: the same
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'mp_p' is declared to point to an entry of 'mp_L' and to be cleared with it (DMibActorEntryCleared), but what is given to it here may not be one, or was looked up before a suspension, during which 'mp_L' can have lost it; give it only an entry of 'mp_L' looked up since the last suspension, or null
}
// An iterator that is a class of its own, of the collection's class (DMibEntryIterator).
namespace NOutside
{
template <typename T> struct [[clang::annotate("malterlib-entry-iterator")]] TCIt { T *m_p; TCIt(T *_p); ~TCIt(); explicit operator bool () const; void f_Remove(); TCIt &operator ++ (); };
template <typename T> struct TCUndeclaredIt { T *m_p; TCUndeclaredIt(T *_p); ~TCUndeclaredIt(); explicit operator bool () const; void f_Remove(); TCUndeclaredIt &operator ++ (); };
struct COther { void f_Clear(); };
struct CApp : CPhaseActor { CList mp_L; DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; COther mp_O;
	void a1() { TCIt<CList> It{&mp_L}; mp_p = nullptr; ++It; mp_L.f_Remove(1); } // C
	void a2() { TCUndeclaredIt<CList> It{&mp_L}; mp_p = nullptr; ++It; mp_L.f_Remove(1); } // W not declared one
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void a3() { TCIt<COther> It{&mp_O}; mp_p = nullptr; ++It; mp_L.f_Remove(1); } // W of another class
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void a4() { for (TCIt<CList> It(&mp_L); It; ) It.f_Remove(); mp_p = nullptr; } // C its end too
	void a5() { mp_L.f_Remove(1); { TCUndeclaredIt<CList> It(&mp_L); } mp_p = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void a6() { mp_L.f_Remove(1); { TCIt<CList> It(&mp_L); } mp_p = nullptr; } // C
};
}
// A test of the pointer after the removal: a read (R285), but where it guards the clearing itself (5.8.2).
namespace NTested
{
bool fg_B(); inline int g_n; inline CEnt *g_pE;
struct CApp : CPhaseActor { CList mp_L; DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; CEnt *mp_o = nullptr;
	void t01() { mp_L.f_Remove(1); int n = mp_p ? 1 : 0; (void)n; mp_p = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t02() { mp_L.f_Remove(1); if (mp_p) mp_p = nullptr; } // C the guard of the clearing
	void t03() { auto *e = mp_L.f_FindEqual(1); mp_L.f_Remove(e); if (e == mp_p) mp_p = nullptr; } // C the test of the entry
	void t04() { mp_L.f_Remove(1); if (!mp_p) return; mp_p = nullptr; } // C
	void t05() { mp_L.f_Remove(1); if (mp_p != nullptr) mp_p = nullptr; } // C
	void t06() { mp_L.f_Remove(1); bool b = mp_p != nullptr; mp_p = nullptr; (void)b; } // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t07() { mp_L.f_Remove(1); bool b = mp_p == mp_o; mp_p = nullptr; (void)b; } // W another pointer
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t08() { mp_L.f_Remove(1); if (mp_p == mp_o) mp_p = nullptr; else mp_p = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t09() { mp_L.f_Remove(1); if (mp_p) { int n = 1; (void)n; } mp_p = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t10() { mp_L.f_Remove(1); while (mp_p) mp_p = nullptr; } // C
	void t11() { mp_L.f_Remove(1); if (mp_p && fg_B()) mp_p = nullptr; else mp_p = nullptr; } // W a call between
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t12() { mp_L.f_Remove(1); g_n = mp_p ? 1 : 0; mp_p = nullptr; } // W stored
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t13() { auto l = [&]() -> int { mp_L.f_Remove(1); return mp_p ? 1 : 0; }; l(); mp_p = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t14() { mp_L.f_Remove(1); if (mp_p == g_pE) mp_p = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
}
