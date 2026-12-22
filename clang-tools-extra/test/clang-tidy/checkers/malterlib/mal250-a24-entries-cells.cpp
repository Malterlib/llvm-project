// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 24, item 1: DMibActorEntriesOf under the new engine, a case for
// each cell of CONTRACTS.md §2.3 (marks: the specification's text; where the
// old engine and the text disagree, the old engine's verdict is built, and
// the line says which disagreement of REDESIGN-STATE.md it is). Differences
// from the old engine: an in-place lambda's result is its `return` (a
// spelling the lowering normalizes); a non-const reference to a collection
// bound to a local and not used is no use (the reference is its place);
// fg_Move of an annotated slot is a view given to a parameter.
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);

struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
struct CDerivedEntry : CEntry {};
inline CEntry g_Foreign;
struct CKey { int m_A = 0; };
struct CHoldsEntry { CEntry *m_p = nullptr; };

namespace NP
{
	template <typename T> struct TCPool
	{
		struct CIterator { T &operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
		T &f_InsertLast() { return fg_ModelResult<T &>(*this); }                 // non-const, no const twin
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }                   // non-const, no const twin
		T const *f_GetConst() const;
		T *f_WithTwin() { return fg_ModelResult<T *>(*this); }
		T const *f_WithTwin() const;
		T *f_Find(T const &_Like) { return fg_ModelResult<T *>(*this); }
		T *f_FindKey(int _Key) { return fg_ModelResult<T *>(*this); }
		T *f_FindKeyTwin(int _Key) { return fg_ModelResult<T *>(*this); }
		T const *f_FindKeyTwin(int _Key) const;
		T *&f_SlotRef(int) { return fg_ModelResult<T *&>(*this); }
		T *f_Variadic(int, ...) { return fg_ModelResult<T *>(*this); }
		virtual T *f_Virtual();
		CIterator begin();
		CIterator end();
	};
	template <typename T> struct DMibIntrusiveCollection TCIntrusive
	{
		using value_type = T;
		T *f_Pop();
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		T const *f_GetFirst() const;
		void f_InsertLast(T *_p) {}
		void f_InsertLastRef(T &_r);
		void f_InsertBase(CEntry *_p);
		void f_InsertCopy(T _Value);
		void f_Emplace(int _Value);
		void f_Clear();
		void f_RemoveKey(CKey _Key);
		void f_TakeKey(CKey _Key);
		void f_TakeHolder(CHoldsEntry _H);
		void f_InsertAfter(TCIntrusive &_Other, T *_pAnchor);
		void f_Swap(TCIntrusive &_Other);
		void f_ForEach(void (*_f)(T *));
		template <typename F> void f_Visit(F &&_f);
		void f_InsertV(int, ...);
		int f_Count();
		int f_Count() const;
		bool f_IsEmpty() const;
		TCIntrusive &f_Fluent();
		T &f_Ref();
		struct CIterator { T &operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
		CIterator f_Iterate();
		CIterator begin();
		CIterator end();
		TCIntrusive() = default;
		TCIntrusive(T *_pFirst);
		TCIntrusive(int _Number);
		TCIntrusive(T &_First, int _Default = 0);
	};
	// The pointer form: a collection whose stored elements are T *.
	template <typename T> struct TCPointers
	{
		using value_type = T *;
		T *f_Pop();
		T *&f_Slot(int);
		T **f_SlotPointer(int);
		T &f_Deref(int);
		T *f_Get(int) const;
		void f_Insert(T *_p);
		struct CIterator { T *&operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
		CIterator begin();
		CIterator end();
	};
}

void fg_TakeIntrusive(NP::TCIntrusive<CEntry> &_C);
void fg_TakeIntrusiveConst(NP::TCIntrusive<CEntry> const &_C);
void fg_TakeSlot(CEntry *&_r);
void fg_TakeSlotConst(CEntry *const &_r);
void fg_Use(CEntry *_p);

struct CState
{
	CState() = default;
	CState(CState const &) = delete;
	CState &operator = (CState const &) = delete;
	DMibActorEntriesOf(mp_Pool) CEntry *fp_First() { return mp_Pool.f_GetFirst(); }
	void fp_Take(DMibActorEntriesOf(mp_Pool) CEntry *_p);
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NP::TCIntrusive<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCur = nullptr;
};

struct CApp : CPhaseActor
{
	// (c) sink: member initializers; (d) source under initialization.
	CApp()
		: m_pA(mp_Pool.f_GetFirst()) // c2-init C
		, m_pB(&g_Foreign) // c2-init W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'm_pB' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be {{.*}}
		, m_pC(fp_First()) // d1-under-initialization W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'm_pC' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be {{.*}}
		, mp_FreeA() // a2-construct-empty C
		, mp_FreeB(5) // a2-construct-number W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_FreeB' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be o{{.*}}
		, mp_FreeC(mp_Pool.f_GetFirst()) // a2-construct-entry C
		, mp_FreeD(&g_Foreign) // a2-construct-foreign W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_FreeD' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be o{{.*}}
	{
	}
	CApp(int)
		: mp_FreeA(*mp_Pool.f_GetFirst()) // a2-construct-defaulted-argument-used W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_FreeA' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be o{{.*}}
	{
	}
	CApp(int, int)
		: mp_FreeA(*mp_Pool.f_GetFirst(), 0) // a2-construct-entry-and-number W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_FreeA' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be o{{.*}}
	{
	}

	DMibActorEntriesOf(mp_Pool) CEntry *fp_First() { return mp_Pool.f_GetFirst(); } // d2-return C
	DMibActorEntriesOf(mp_Pool) CEntry *fp_Foreign() { return &g_Foreign; } // d2-return W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'fp_Foreign' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may n{{.*}}
	DMibActorEntriesOf(mp_Pool) CEntry *fp_Null() { return nullptr; } // d2-return-null C
	DMibActorEntriesOf(mp_Pool) CEntry *fp_OfState() { return mp_State.mp_Pool.f_GetFirst(); } // d2-return-other-path W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'fp_OfState' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may n{{.*}}
	DMibActorEntriesOf(mp_Pool) CEntry &fp_Ref() { return *mp_Pool.f_GetFirst(); } // d2-return-reference C
	void fp_Take(DMibActorEntriesOf(mp_Pool) CEntry *_p);
	void fp_TakeRef(DMibActorEntriesOf(mp_Pool) CEntry &_r);

	void f_SourceCollections(bool _b, CApp &_Other)
	{
		m_pCur = mp_Free.f_Pop(); // a1-source C
		m_pCur = _Other.mp_Free.f_Pop(); // a1-source-other-object W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		m_pCur = mp_State.mp_Free.f_Pop(); // a1-source-other-path W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		m_pCur = (_b ? mp_FreeA : mp_FreeB).f_Pop(); // a1-conditional-same C
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		m_pCur = mp_Ptrs.f_Pop(); // a1-pointer-form-stored C
		m_pCur = &mp_Ptrs.f_Deref(0); // a1-pointer-form-reference-is-lookup W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:13: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		m_pCur = mp_Ptrs.f_Slot(0); // a1-pointer-form-slot-loaded-at-once C
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		m_pCur = *mp_Ptrs.f_SlotPointer(0); // a3-pointer-to-slot W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:13: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		m_pCur = mp_Ptrs.f_Get(0); // a1-pointer-form-const C
		CEntry &r = *mp_Free.f_GetFirst(); // a1-intrusive-reference
		m_pCur = &r; // a1-intrusive-reference C
		for (CEntry *p : mp_Ptrs) // a2-range-for-by-value C
			m_pCur = p; // a1-range-for-element C
		for (CEntry &e : mp_Free) // a2-range-for-reference-intrusive W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:20: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
			m_pCur = &e;
	}

	void f_SinkCollections(CApp &_Other, NP::TCIntrusive<CEntry> &_Foreign, CEntry *_pUnknown)
	{
		mp_FreeA = mp_FreeB; // a2-assign-same-path C
		mp_FreeA = _Other.mp_FreeA; // a2-assign-other-object W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_FreeA' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be o{{.*}}
		mp_FreeA = _Foreign; // a2-assign-foreign W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_FreeA' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be o{{.*}}
		mp_FreeA = {}; // a2-assign-empty C
		mp_FreeA = NP::TCIntrusive<CEntry>(); // a2-assign-empty C
		mp_FreeA = NP::TCIntrusive<CEntry>(5); // a2-assign-made-number W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_FreeA' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be o{{.*}}
		mp_FreeA = fg_Move(mp_FreeB); // a2-move-same-path C
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_FreeB' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what i{{.*}}
		mp_Free.f_InsertLast(mp_Pool.f_GetFirst()); // a2-insert C
		mp_Free.f_InsertLast(&g_Foreign); // a2-insert W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_InsertLast(nullptr); // a2-insert-null C
		mp_Free.f_InsertLastRef(*mp_Pool.f_GetFirst()); // a2-insert-reference C
		mp_Free.f_InsertBase(mp_Pool.f_GetFirst()); // a2-argument-related-base C
		mp_Free.f_InsertBase(_pUnknown); // a2-argument-related-base W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_Clear(); // a2-removal C
		mp_Free.f_RemoveKey(CKey{}); // a2-removal-key C
		(void)mp_Free.f_Count(); // a2-accessor-const-twin C
		(void)mp_Free.f_IsEmpty(); // a2-const C
		mp_Free.f_Emplace(1); // a2-other-non-const W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		mp_Free.f_TakeKey(CKey{}); // a2-key-but-no-insert W
		mp_Free.f_TakeHolder(CHoldsEntry{}); // a2-argument-holds-element W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_InsertAfter(_Foreign, mp_Pool.f_GetFirst()); // a2-argument-other-collection W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_InsertAfter(mp_FreeA, mp_Pool.f_GetFirst()); // a2-argument-same-path-collection C
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_FreeA' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what i{{.*}}
		mp_Free.f_Swap(_Foreign); // a2-swap-foreign W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_InsertCopy(g_Foreign); // a2-element-by-value W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		mp_Free.f_ForEach(nullptr); // a2-callable-null C
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:21: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_ForEach([](CEntry *) {}); // a2-callable W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:21: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_Visit([](CEntry *) {}); // a2-callable-template W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:19: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_InsertV(1, &g_Foreign); // a2-variadic-extra W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_InsertV(1, 2); // a2-variadic-extra-number W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	}

	void f_CallResults()
	{
		auto It = mp_Free.f_Iterate(); // a3-iterator-outside-range-for W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		(void)It;
		mp_Free.f_Fluent().f_Clear(); // a3-fluent-then-removal C
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		CEntry &r = mp_Free.f_Ref(); // a3-intrusive-reference C
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		(void)r;
		mp_Ptrs.f_Slot(1) = mp_Pool.f_GetFirst(); // a3-slot-assigned-proven C
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		mp_Ptrs.f_Slot(1) = &g_Foreign; // a3-slot-assigned-foreign W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:23: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		CEntry *&rSlot = mp_Ptrs.f_Slot(2); // a3-slot-not-loaded-at-once W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		(void)rSlot;
		CEntry **ppSlot = mp_Ptrs.f_SlotPointer(3); // a3-pointer-to-slot W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		(void)ppSlot;
	}

	void f_Leaving()
	{
		auto &rFree = mp_Free; // a4-mutable-view-local W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		(void)rFree;
		auto const &rConst = mp_Free; // a4-const-view C
		(void)rConst;
		fg_TakeIntrusive(mp_Free); // a4-mutable-view-argument W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		fg_TakeIntrusiveConst(mp_Free); // a4-const-argument C
		auto *pFree = &mp_Free; // a4-address W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
		(void)pFree;
		fg_TakeSlot(m_pCur); // c4-slot-mutable-view W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wha{{.*}}
		fg_TakeSlotConst(m_pCur); // c4-slot-const-view C
		CEntry **ppCur = &m_pCur; // c4-slot-address W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wha{{.*}}
		(void)ppCur;
		auto fTake = &CApp::fp_Take; // c4-pointer-formation W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: a pointer to 'fp_Take', which has a parameter declared to hold entries of a member (DMibActorEntriesOf), can call i{{.*}}
		(void)fTake;
		auto pMember = &CApp::m_pCur; // c4-pointer-to-member W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: a pointer to 'm_pCur', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), is taken here, through {{.*}}
		(void)pMember;
		auto fKeep = [&r = m_pCur] { (void)r; }; // c4-init-capture-by-reference W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wha{{.*}}
		(void)fKeep;
	}

	void f_SourceSlots(CApp &_Other, DMibActorEntriesOf(mp_Pool) CEntry *_pGiven, bool _b)
	{
		m_pCur = m_pA; // c1-member-same-path C
		m_pCur = _Other.m_pA; // c1-member-other-object W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		m_pCur = mp_State.m_pCur; // c1-member-other-path W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		m_pCur = _pGiven; // c1-parameter C
		m_pCur = m_pOtherMember; // c1-member-of-another-member W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		m_pCur = fp_First(); // d1-call-same-path C
		m_pCur = _Other.fp_First(); // d1-call-other-object W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		m_pCur = mp_State.fp_First(); // d1-call-other-path W
// (Assignment 79, the second audit's F6: the lookup's result is its entry only, no `unknown` beside it, whose store was
// judged a change of mp_Pool at :3 here and on the next line.)
// CHECK-MESSAGES: :[[@LINE-3]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		mp_State.m_pCur = mp_State.fp_First(); // d1-call-state-path C
		mp_State.m_pCur = mp_State.mp_Pool.f_GetFirst(); // c2-state-path C
		mp_State.m_pCur = mp_Pool.f_GetFirst(); // c2-state-path-mismatch W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		mp_pState->m_pCur = mp_pState->mp_Pool.f_GetFirst(); // c2-pointer-member-path C
		mp_Mutable.m_pCur = mp_Mutable.mp_Pool.f_GetFirst(); // c2-mutable-member-path W
		mp_States[0].m_pCur = mp_States[0].mp_Pool.f_GetFirst(); // c2-element-path W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		_Other.m_pCur = _Other.mp_Pool.f_GetFirst(); // c2-other-object W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		_Other.m_pCur = nullptr; // c2-other-object-null C
		auto &Self = *this;
		Self.m_pCur = Self.mp_Pool.f_GetFirst(); // c2-local-reference-to-this C
		m_pCur = _b ? fp_First() : _pGiven; // b-conditional C
		m_pCur = (fp_First(), _pGiven); // b-comma C
		m_pCur = fg_Move(_pGiven); // b-move C
		m_pCur = mp_Pool.f_GetFirst() + 1; // b-stepped W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		CEntry *pLocal = mp_Pool.f_GetFirst();
		m_pCur = pLocal; // b-local-all-stores C
		CEntry *pMixed = mp_Pool.f_GetFirst();
		if (_b)
			pMixed = &g_Foreign;
		m_pCur = pMixed; // b-local-one-store-unproven W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		[this, pLocal] { m_pCur = pLocal; }(); // b-capture-by-copy C
		m_pCur = [this] { return mp_Pool.f_GetFirst(); }(); // b-in-place-lambda W
	}

	void f_ListB(int _Key)
	{
		m_pCur = &mp_Pool.f_InsertLast(); // b-accessor-no-const-twin C?  (§3.6 requires const or a const twin)
		m_pCur = mp_Pool.f_GetFirst(); // b-accessor-no-const-twin C?
		m_pCur = mp_Pool.f_WithTwin(); // b-accessor-twin C
		m_pCur = const_cast<CEntry *>(mp_Pool.f_GetConst()); // b-accessor-const-cast W?
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		m_pCur = mp_Pool.f_Find(g_Foreign); // b-accessor-argument-gives-back W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		m_pCur = mp_Pool.f_FindKey(_Key); // b-accessor-key-no-twin C?
		m_pCur = mp_Pool.f_FindKeyTwin(_Key); // b-accessor-key-twin C
		m_pCur = mp_Pool.f_SlotRef(0); // b-member-slot-not-entry W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:12: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_SlotRef' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		m_pCur = mp_Pool.f_Variadic(0); // b-variadic-accessor W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		m_pCur = mp_Pool.f_Virtual(); // b-virtual-accessor W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:12: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_Virtual' is called on it here, which the lists don't say keeps its entries (names rule N1a)
		m_pCur = &*mp_Pool.begin(); // b-iterator-dereferenced C
		for (CEntry &e : mp_Pool)
			m_pCur = &e; // b-range-for-reference C
		for (CEntry e : mp_Pool)
			m_pCur = &e; // b-range-for-copy W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		m_pCur = fp_PartOfPool(); // b-returns-part W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		m_pCur = m_pOtherMember; // b-other-member W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		fp_Take(mp_Pool.f_GetFirst()); // c3-parameter C
		fp_Take(&g_Foreign); // c3-parameter W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		fp_TakeRef(*mp_Pool.f_GetFirst()); // c3-parameter-reference C
		mp_State.fp_Take(mp_State.mp_Pool.f_GetFirst()); // c3-parameter-state-path C
		mp_State.fp_Take(mp_Pool.f_GetFirst()); // c3-parameter-path-mismatch W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
	}

	DMibReturnsPart(mp_Pool) CEntry *fp_PartOfPool();

	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool;
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool2;
	DMibActorEntriesOf(mp_Pool) NP::TCIntrusive<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) NP::TCIntrusive<CEntry> mp_FreeA;
	DMibActorEntriesOf(mp_Pool) NP::TCIntrusive<CEntry> mp_FreeB;
	DMibActorEntriesOf(mp_Pool) NP::TCIntrusive<CEntry> mp_FreeC;
	DMibActorEntriesOf(mp_Pool) NP::TCIntrusive<CEntry> mp_FreeD;
	DMibActorEntriesOf(mp_Pool) NP::TCPointers<CEntry> mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pA = nullptr;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pB = nullptr;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pC = nullptr;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCur = nullptr;
	DMibActorEntriesOf(mp_Pool2) CEntry *m_pOtherMember = nullptr;
	CState mp_State;
	CState *mp_pState = nullptr;
	mutable CState mp_Mutable;
	CState mp_States[2];
};

// No value: a member with no default member initializer.
struct CNoValue
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'CNoValue' declares 'm_pNone', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its copy as{{.*}}
{
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pNone; // c2-no-value W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_pNone' is declared to point to an entry (DMibActorEntriesOf), but has no default member initializer, so it can h{{.*}}
	CNoValue(CNoValue const &) = delete;
};

// The class rule: an implicit copy of a class declaring an annotated member.
struct CClassRule // a4-class-rule W
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'CClassRule' declares 'mp_Free', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its copy {{.*}}
{
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NP::TCIntrusive<CEntry> mp_Free;
};

// The bound call: an entries parameter of an actor's member function.
struct CActorApp : CActor
{
	void f_Take(DMibActorEntriesOf(mp_Pool) CEntry *_p);
	TCFuture<int> f_Run(TCActor<CActorApp> _Actor)
	{
		co_await _Actor(&CActorApp::f_Take, mp_Pool.f_GetFirst()); // c3-bound-call C?
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		co_await _Actor(&CActorApp::f_Take, &g_Foreign); // c3-bound-call W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		co_await _Actor(&CActorApp::f_Take, nullptr); // c3-bound-call-null C
		co_return 0;
	}
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool;
};
