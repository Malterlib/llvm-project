// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A removal that is given several things that can name an entry: a test of the pointer against one of them settles nothing, against each of
// them it does (R313). W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; struct CEnt { int m_i; }; struct CLess { bool operator () (int, int) const; };
namespace NTwo { template <typename t_CKey, typename t_CValue> struct TCMap { struct CIterator { t_CValue *m_p; }; CIterator f_GetIterator(); DMibGivesEntry t_CValue *f_FindEqual(int _i); DMibRemovesEntries void f_Clear(); DMibRemovesEntries void f_Remove(t_CValue *_p); DMibRemovesEntries void f_RemoveRange(t_CValue *_pA, t_CValue *_pB); DMibRemovesEntries void f_RemoveRefs(t_CValue &_A, t_CValue &_B); DMibRemovesEntries void f_RemoveN(t_CValue *_p, int _n); DMibRemovesEntries void f_RemoveBy(t_CValue *_p, CLess const &_fLess); DMibRemovesEntries void f_RemoveThree(t_CValue *_pA, t_CValue *_pB, t_CValue *_pC); DMibRemovesEntries void f_RemoveTo(t_CValue *_p, CIterator _i); }; }
struct CApp : CPhaseActor { NTwo::TCMap<int, CEnt> mp_L; DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; CEnt *mp_pLast = nullptr;
	void one(CEnt *e) { mp_L.f_Remove(e); if (mp_p == e) mp_p = nullptr; } // C
	void oneb(CEnt *e) { if (mp_p == e) mp_p = nullptr; mp_L.f_Remove(e); } // C
	void onem(CEnt *e) { mp_L.f_Remove(e); e = nullptr; if (mp_p == e) mp_p = nullptr; } // W the variable moved
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void two(CEnt *e, CEnt *e2) { mp_L.f_RemoveRange(e, e2); if (mp_p == e) mp_p = nullptr; } // W it can be the other's
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void twob(CEnt *e, CEnt *e2) { if (mp_p == e) mp_p = nullptr; mp_L.f_RemoveRange(e, e2); } // W before
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void twom(CEnt *e, CEnt *e2) { mp_L.f_RemoveRange(e, e2); e2 = nullptr; if (mp_p == e) mp_p = nullptr; } // W the other moved
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void twomb(CEnt *e, CEnt *e2) { if (mp_p == e) mp_p = nullptr; e2 = nullptr; mp_L.f_RemoveRange(e, e2); } // W before: what a null end is taken for is the removal's own
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void two2(CEnt *e, CEnt *e2) { mp_L.f_RemoveRange(e, e2); if (mp_p == e2) mp_p = nullptr; } // W the second alone
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void both(CEnt *e, CEnt *e2) { mp_L.f_RemoveRange(e, e2); if (mp_p == e) mp_p = nullptr; if (mp_p == e2) mp_p = nullptr; } // C each
	void bothb(CEnt *e, CEnt *e2) { if (mp_p == e2) mp_p = nullptr; if (mp_p == e) mp_p = nullptr; mp_L.f_RemoveRange(e, e2); } // C before
	void bothor(CEnt *e, CEnt *e2) { mp_L.f_RemoveRange(e, e2); if (mp_p == e || mp_p == e2) mp_p = nullptr; } // C in one condition
	void bothorb(CEnt *e, CEnt *e2) { if (mp_p == e || mp_p == e2) mp_p = nullptr; mp_L.f_RemoveRange(e, e2); } // C
	void bothand(CEnt *e, CEnt *e2) { mp_L.f_RemoveRange(e, e2); if (mp_p == e && mp_p == e2) mp_p = nullptr; } // W only where it is both
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void bothm(CEnt *e, CEnt *e2) { mp_L.f_RemoveRange(e, e2); if (mp_p == e) mp_p = nullptr; e2 = nullptr; if (mp_p == e2) mp_p = nullptr; } // W moved between the tests
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void bothway(CEnt *e, CEnt *e2, bool _b) { mp_L.f_RemoveRange(e, e2); if (mp_p == e) mp_p = nullptr; if (_b) { if (mp_p == e2) mp_p = nullptr; } } // W one of them on one way
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void twice(CEnt *e, CEnt *e2) { mp_L.f_RemoveRange(e, e2); if (mp_p == e) mp_p = nullptr; if (mp_p == e) mp_p = nullptr; } // W the same twice
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void same(CEnt *e) { mp_L.f_RemoveRange(e, e); if (mp_p == e) mp_p = nullptr; } // C one variable twice
	void null(CEnt *e, CEnt *e2) { mp_L.f_RemoveRange(e, e2); if (mp_p) mp_p = nullptr; } // C a test for null
	void clear(CEnt *e, CEnt *e2) { mp_L.f_RemoveRange(e, e2); mp_p = nullptr; } // C
	void refs(CEnt &_A, CEnt &_B) { mp_L.f_RemoveRefs(_A, _B); if (mp_p == &_A) mp_p = nullptr; } // W by references
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void refsb(CEnt &_A, CEnt &_B) { mp_L.f_RemoveRefs(_A, _B); if (mp_p == &_A) mp_p = nullptr; if (mp_p == &_B) mp_p = nullptr; } // W known false: a reference parameter isn't followed into a test
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void other(CEnt *e) { mp_L.f_RemoveRange(e, mp_pLast); if (mp_p == e) mp_p = nullptr; } // W the other in no variable of the function
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void found(CEnt *e) { mp_L.f_RemoveRange(e, mp_L.f_FindEqual(2)); if (mp_p == e) mp_p = nullptr; } // W by a call
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void nul(CEnt *e) { mp_L.f_RemoveRange(e, nullptr); if (mp_p == e) mp_p = nullptr; } // C null names none
	void num(CEnt *e, int n) { mp_L.f_RemoveN(e, n); n = 1; if (mp_p == e) mp_p = nullptr; } // C a number names none
	void cmp(CEnt *e, CLess const &_f) { mp_L.f_RemoveBy(e, _f); if (mp_p == e) mp_p = nullptr; } // C nor does a comparator
	void iter(CEnt *e) { mp_L.f_RemoveTo(e, mp_L.f_GetIterator()); if (mp_p == e) mp_p = nullptr; } // W an iterator does
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void three(CEnt *e, CEnt *e2, CEnt *e3) { mp_L.f_RemoveThree(e, e2, e3); if (mp_p == e) mp_p = nullptr; if (mp_p == e2) mp_p = nullptr; } // W two of three
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void threeb(CEnt *e, CEnt *e2, CEnt *e3) { mp_L.f_RemoveThree(e, e2, e3); if (mp_p == e) mp_p = nullptr; if (mp_p == e3) mp_p = nullptr; if (mp_p == e2) mp_p = nullptr; } // C each
	void mixed(CEnt *e, CEnt *e2) { if (mp_p == e) mp_p = nullptr; mp_L.f_RemoveRange(e, e2); if (mp_p == e2) mp_p = nullptr; } // W known false: one before and one after
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void branch(CEnt *e, CEnt *e2, bool _c) { if (_c) { mp_L.f_RemoveRange(e, e2); if (mp_p == e) mp_p = nullptr; } else { mp_L.f_RemoveRange(e, e2); } if (mp_p == e2) mp_p = nullptr; } // W the second removal only
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void share(CEnt *e, CEnt *e2) { mp_L.f_RemoveRange(e, e2); mp_L.f_Remove(e); if (mp_p == e) mp_p = nullptr; } // W the first, not the second
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
// What a call removes, not what it is given beside it (R313): a move into another collection unlinks the entry it is given, and the place it
// goes to is an entry of the other one.
struct CItem { int m_i; }; struct CItemBase { int m_n; }; struct CItemOf : CItemBase { int m_i; }; struct CLog { int m_n; }; struct CUndefined;
namespace NMove { template <typename t_CData> struct TCLinkedList { struct CIterator { t_CData *m_p; CIterator &operator ++ (); explicit operator bool () const; operator t_CData * () const; }; DMibGivesEntry CIterator f_GetIterator(); DMibGivesEntry t_CData &f_GetFirst(); DMibAddsEntry void f_InsertAfter(DMibUnlinksEntry t_CData *_p, t_CData const &_After); DMibAddsEntry void f_InsertBefore(DMibUnlinksEntry t_CData *_p, t_CData const &_Before); DMibAddsEntry void f_InsertAt(DMibUnlinksEntry t_CData *_p, CIterator const &_At); DMibRemovesEntries void f_Remove(t_CData &_Data); template <typename t_X> DMibRemovesEntries void f_RemoveX(t_CData *_p, t_X _x); }; }
struct CMove : CPhaseActor { NMove::TCLinkedList<CItem> mp_A; NMove::TCLinkedList<CItem> mp_B; DMibActorEntryCleared(mp_A) CItem *mp_p = nullptr;
	void m_ref() { CItem *e = &mp_A.f_GetFirst(); CItem *a = &mp_B.f_GetFirst(); mp_B.f_InsertAfter(e, *a); if (mp_p == e) mp_p = nullptr; } // C behind one of the other list
	void m_refb() { CItem *e = &mp_A.f_GetFirst(); CItem *a = &mp_B.f_GetFirst(); if (mp_p == e) mp_p = nullptr; mp_B.f_InsertAfter(e, *a); } // C cleared before
	void m_before() { CItem *e = &mp_A.f_GetFirst(); CItem *a = &mp_B.f_GetFirst(); mp_B.f_InsertBefore(e, *a); if (mp_p == e) mp_p = nullptr; } // C
	void m_it() { CItem *e = &mp_A.f_GetFirst(); mp_B.f_InsertAt(e, mp_B.f_GetIterator()); if (mp_p == e) mp_p = nullptr; } // C at an iterator
	void m_held() { CItem *e = &mp_A.f_GetFirst(); auto i = mp_B.f_GetIterator(); mp_B.f_InsertAt(e, i); if (mp_p == e) mp_p = nullptr; } // C one held in a variable
	void m_heldb() { CItem *e = &mp_A.f_GetFirst(); auto i = mp_B.f_GetIterator(); if (mp_p == e) mp_p = nullptr; mp_B.f_InsertAt(e, i); } // C
	void m_loop() { for (auto i = mp_A.f_GetIterator(); i; ) { CItem *e = i; ++i; mp_B.f_InsertAt(e, mp_B.f_GetIterator()); if (mp_p == e) mp_p = nullptr; } } // C each in a loop
	void m_first() { CItem *e = &mp_A.f_GetFirst(); mp_B.f_InsertAfter(e, mp_B.f_GetFirst()); if (mp_p == e) mp_p = nullptr; } // C the place by a call
	void m_wrong() { CItem *e = &mp_A.f_GetFirst(); CItem *a = &mp_B.f_GetFirst(); mp_B.f_InsertAfter(e, *a); if (mp_p == a) mp_p = nullptr; } // W a test of the place
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'mp_A' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void m_never() { CItem *e = &mp_A.f_GetFirst(); CItem *a = &mp_B.f_GetFirst(); mp_B.f_InsertAfter(e, *a); } // W none
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'mp_A' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void x_log(CItem *e, CLog *_pLog) { mp_A.f_RemoveX(e, _pLog); if (mp_p == e) mp_p = nullptr; } // C a pointer to anything else
	void x_lit(CItem *e) { mp_A.f_RemoveX(e, "a"); if (mp_p == e) mp_p = nullptr; } // C a literal
	void x_num(CItem *e, int n) { mp_A.f_RemoveX(e, &n); if (mp_p == e) mp_p = nullptr; } // C the address of a number
	void x_logw(CItem *e, CLog *_pLog) { mp_A.f_RemoveX(e, _pLog); } // W none
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_A' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void x_same(CItem *e, CItem *e2) { mp_A.f_RemoveX(e, e2); if (mp_p == e) mp_p = nullptr; } // W to an entry
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_A' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void x_void(CItem *e, void *_pV) { mp_A.f_RemoveX(e, _pV); if (mp_p == e) mp_p = nullptr; } // W untyped
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_A' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void x_ptrs(CItem *e, CItem **_ppMore) { mp_A.f_RemoveX(e, _ppMore); if (mp_p == e) mp_p = nullptr; } // W to pointers to entries
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_A' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void x_undef(CItem *e, CUndefined *_pU) { mp_A.f_RemoveX(e, _pU); if (mp_p == e) mp_p = nullptr; } // W to a class that nothing defines
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_A' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
struct CDerived : CPhaseActor { NMove::TCLinkedList<CItemOf> mp_A; DMibActorEntryCleared(mp_A) CItemOf *mp_p = nullptr;
	void x_base(CItemOf *e, CItemBase *_pB) { mp_A.f_RemoveX(e, _pB); if (mp_p == e) mp_p = nullptr; } // W to a base of an entry
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_A' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
// A function that removes more than the one entry it is given (R316 (b)): no declaration says so, and a test of that one settles its way.
namespace NMany { template <typename t_CKey, typename t_CValue> struct TCMap { DMibRemovesEntries void f_RemoveFrom(t_CValue *_pFirst); }; }
struct CMany : CPhaseActor { NMany::TCMap<int, CEnt> mp_L; DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr;
	void k_from(CEnt *e) { mp_L.f_RemoveFrom(e); if (mp_p == e) mp_p = nullptr; } // C known miss: all from it on are removed
};
// In a buffer a removal or an insertion can move every entry: only null settles a way (R317). The same code on a node-stable list is right.
namespace NBuffer { template <typename t_CData> struct TCVector { t_CData *m_pData; ~TCVector(); DMibRemovesEntries t_CData *f_InsertLast(t_CData const &_Data); DMibRemovesEntries t_CData *f_InsertLast(t_CData const *_pData, int _Len = 1); DMibRemovesEntries t_CData &f_Push(t_CData const &_Data); DMibRemovesEntries void f_Remove(t_CData *_p); DMibRemovesEntries void f_Clear(); }; template <typename t_CData> struct TCLinkedList { DMibRemovesEntries void f_Remove(t_CData *_p); DMibAddsEntry t_CData &f_Insert(t_CData const &_Data); }; }
struct CBuffer : CPhaseActor { CBuffer(CBuffer const &) = delete; CBuffer &operator = (CBuffer const &) = delete; NBuffer::TCVector<CEnt> mp_V; DMibActorEntryCleared(mp_V) CEnt *mp_p = nullptr; NBuffer::TCLinkedList<CEnt> mp_S; DMibActorEntryCleared(mp_S) CEnt *mp_s = nullptr;
	void b_ref(CEnt *e) { mp_V.f_InsertLast(*e); if (mp_p == e) mp_p = nullptr; } // W every entry can move
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_V' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b_ptr(CEnt *e) { mp_V.f_InsertLast(e); if (mp_p == e) mp_p = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_V' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b_before(CEnt *e) { if (mp_p == e) mp_p = nullptr; mp_V.f_Push(*e); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_V' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b_remove(CEnt *e) { mp_V.f_Remove(e); if (mp_p == e) mp_p = nullptr; } // W what lies after it moves
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_V' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b_else(CEnt *e) { mp_V.f_Push(*e); if (mp_p != e) return; mp_p = nullptr; } // W on the way out
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_V' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b_loop(CEnt *e, int n) { while (n--) { mp_V.f_Push(*e); if (mp_p == e) mp_p = nullptr; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'mp_V' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b_null(CEnt *e) { mp_V.f_InsertLast(*e); mp_p = nullptr; } // C null
	void b_nullb(CEnt *e) { mp_p = nullptr; mp_V.f_InsertLast(*e); } // C before
	void b_test(CEnt *e) { mp_V.f_InsertLast(*e); if (mp_p) mp_p = nullptr; } // C a test for null
	void b_both(CEnt *e) { mp_V.f_InsertLast(*e); if (mp_p == e) mp_p = nullptr; else mp_p = nullptr; } // W known false: the comparison reads what has moved (R285)
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_V' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void s_remove(CEnt *e) { mp_S.f_Remove(e); if (mp_s == e) mp_s = nullptr; } // C node-stable
	void s_before(CEnt *e) { if (mp_s == e) mp_s = nullptr; mp_S.f_Remove(e); } // C
	void s_insert(CEnt *e) { mp_S.f_Insert(*e); if (mp_s == e) mp_s = nullptr; } // C an insertion moves nothing
};
using CAlias = NBuffer::TCVector<CEnt>; struct CNamed : CPhaseActor { CNamed(CNamed const &) = delete; CNamed &operator = (CNamed const &) = delete; CAlias mp_V; DMibActorEntryCleared(mp_V) CEnt *mp_p = nullptr;
	void a_ref(CEnt *e) { mp_V.f_InsertLast(*e); if (mp_p == e) mp_p = nullptr; } // W by another name of the type
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_V' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void a_null(CEnt *e) { mp_V.f_InsertLast(*e); mp_p = nullptr; } // C
};
