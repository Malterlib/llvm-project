// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// VERIFY-GRAMMAR B, DMibActorEntriesOf: one case for each line of proven(V)
// and of where it is asked (accepted, marked C), and one for each "otherwise"
// family (reported, marked W).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);

struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;

namespace NB
{
	template <typename T> struct TCPool
	{
		struct CIterator { T &operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
		T &f_InsertLast() { return fg_ModelResult<T &>(*this); }
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		T &operator [] (int);
		CIterator begin();
		CIterator end();
		T *f_Find(T const &_Like) { return fg_ModelResult<T *>(*this); }
	};
	template <typename T> struct TCFreeBase { T *f_PopBase(); };
	template <typename T> struct DMibIntrusiveCollection TCFree : TCFreeBase<T>
	{
		using value_type = T;
		T *f_Pop();
		void f_InsertLast(T *_p) {}
		bool f_IsEmpty() const;
		int f_Count();
		int f_Count() const;
		void f_InsertCopy(T _Value);
		void f_Emplace(int _Value);
		void f_Clear();
		struct CIterator { T &operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
		CIterator f_Iterate();
	};
	template <typename T> struct TCIndex
	{
		using value_type = T;
		T &operator [] (int);
		T const &operator [] (int) const;
		T &f_Get(int);
		T const &f_Get(int) const;
		T *f_Slot(int);
		void f_Insert(T const &);
		struct CIterator { T &operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
		CIterator begin();
		CIterator end();
	};
}

struct CState
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'CState' declares 'mp_Free', a member declared to hold entri{{.*}}
{
	void f_Bind()
	{
		auto &[Pool, Free, Current] = *this;
		Current = Pool.f_GetFirst(); // C a structured binding of `*this`
		Current = &g_Foreign; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	}
	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NB::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};

struct CApp : CPhaseActor
{
	CApp()
		: m_pCurrent(&mp_Pool.f_InsertLast()) // C a member initializer, an accessor of the member
		, m_pOther(&g_Foreign) // W a member initializer not proven
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_pOther' is declared to point to an entry of 'mp_Pool' (DM{{.*}}
	{
	}

	DMibActorEntriesOf(mp_Pool) CEntry *fp_First() { return mp_Pool.f_GetFirst(); } // C
	DMibActorEntriesOf(mp_Pool) CEntry *fp_Foreign() { return &g_Foreign; } // W a return not proven
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'fp_Foreign' is declared to point to an entry of 'mp_Pool' ({{.*}}
	DMibReturnsPart(mp_Pool) CEntry *fp_PartOfPool(); // VERIFY-GRAMMAR E: a part of mp_Pool, not an entry by that
	DMibReturnsPart() CEntry *fp_PartOfObject();
	void fp_Take(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry);
	void fp_TakeRef(DMibActorEntriesOf(mp_Pool) CEntry &_Entry);

	void f_Proven(bool _b, DMibActorEntriesOf(mp_Pool) CEntry *_pGiven)
	{
		m_pCurrent = nullptr;                      // C null
		m_pCurrent = {};                           // C value-initialized
		m_pCurrent = &mp_Pool.f_InsertLast();      // C an accessor's reference, its address
		m_pCurrent = mp_Pool.f_GetFirst();         // C an accessor's pointer
		fp_TakeRef(*mp_Pool.f_GetFirst());         // C its dereference
		m_pCurrent = &*mp_Pool.begin();            // C an iterator of the owner
		m_pCurrent = mp_Free.f_Pop();              // C a T * from a collection annotated alike
		m_pCurrent = mp_Free.f_PopBase();          // C also by a member function of a base of it
		m_pCurrent = mp_Index.f_Get(0);            // C a slot of one, loaded at once
		m_pCurrent = _pGiven;                      // C a parameter annotated alike
		m_pCurrent = m_pOther;                     // C a member annotated alike
		m_pCurrent = fp_First();                   // C a call annotated alike
		m_pCurrent = _b ? fp_First() : nullptr;    // C a conditional
		m_pCurrent = (fp_First(), nullptr);        // C a comma
		m_pCurrent = NMib::fg_Move(_pGiven);       // C a recognised move
		m_pCurrent = fp_PartOfPool();              // W a part of mp_Pool isn't an entry of it (round 322: only DMibActorEntriesOf vouches)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		CEntry *pLocal = mp_Pool.f_GetFirst();
		if (_b)
			pLocal = nullptr;
		m_pCurrent = pLocal;                       // C a tracked local whose reaching values are proven
		for (CEntry &Entry : mp_Pool)
			m_pCurrent = &Entry;                   // C the loop variable of a range-for over the member
		[this, pCopy = pLocal] { m_pCurrent = pCopy; }(); // C an init capture of a lambda that isn't mutable
		[this, pLocal] { m_pCurrent = pLocal; }(); // C a by-copy capture
		fp_Take(mp_Pool.f_GetFirst());             // C given to an annotated parameter
		mp_Free.f_InsertLast(mp_Pool.f_GetFirst()); // C given to an annotated collection
		mp_Index.f_Get(1) = &mp_Pool.f_InsertLast(); // C a slot assigned what is proven
		(void)mp_Free.f_Count();                   // C a number (an accessor: a const twin)
		mp_Free.f_Clear();                         // C a removal (RemovingMethods)
		(void)mp_Free.f_IsEmpty();                 // C const, a read
		mp_State.m_pCurrent = mp_State.mp_Pool.f_GetFirst(); // C a by-value member is a path
		mp_pInternal->m_pCurrent = mp_pInternal->mp_Pool.f_GetFirst(); // C a pointer member dereferenced
		auto &State = mp_State;
		State.m_pCurrent = State.mp_Pool.f_GetFirst(); // C a local reference made from a path
		auto *pPool = &mp_Pool;
		m_pCurrent = pPool->f_GetFirst();          // C a local pointer made from a path, never assigned
	}

	void f_Unproven(CState &_Other, bool _b, CEntry *_pUnknown, DMibActorEntriesOf(mp_Pool) CEntry *_pGiven)
	{
		m_pCurrent = &g_Foreign;                   // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		m_pCurrent = _pUnknown;                    // W a parameter not annotated
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		m_pCurrent = fp_PartOfObject();            // W a part of the object as a whole isn't an entry (E)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		m_pCurrent = mp_State.mp_Pool.f_GetFirst(); // W the member of another path
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		_Other.m_pCurrent = _Other.mp_Pool.f_GetFirst(); // W a parameter isn't a path
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		m_pCurrent = _b ? fp_First() : _pUnknown;  // W an arm not proven
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		m_pCurrent = mp_Pool.f_Find(*_pGiven);     // W an accessor given an element
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		m_pCurrent = [this] { return mp_Pool.f_GetFirst(); }(); // W what an in-place lambda gives is a boundary
		CEntry *pLocal = mp_Pool.f_GetFirst();
		CEntry *&rpLocal = pLocal;
		m_pCurrent = pLocal;                       // W a local that isn't tracked
		(void)rpLocal;
		CEntry *pStepped = mp_Pool.f_GetFirst();
		m_pCurrent = pStepped + 1;                 // W an entry pointer stepped
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		[this, pCopy = mp_Pool.f_GetFirst()]() mutable { m_pCurrent = pCopy; }(); // W a capture of a mutable lambda
		for (int i = 0; i < 2; ++i)
		{
			CState Local;
			Local.m_pCurrent = Local.mp_Pool.f_GetFirst(); // W a by-value local isn't a path
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		}
		mp_Free.f_InsertLast(_pUnknown);           // W given to an annotated collection
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free.f_Emplace(1);                      // W neither an insert given an entry, a removal nor an accessor
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free.f_InsertCopy(CEntry{});            // W an element by value
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		auto It = mp_Free.f_Iterate();             // W an iterator outside a range-for
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		(void)It;
		CEntry *&rpSlot = mp_Index.f_Get(2);       // W a slot not loaded at once
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		(void)rpSlot;
		for (CEntry *&rpEach : mp_Index)           // W a range-for whose loop variable isn't by value
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given he{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
			(void)rpEach;
		mp_Index.f_Get(3) = _pUnknown;             // W a slot assigned what isn't proven
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		fp_Take(_pUnknown);                        // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
		_Other.m_pCurrent = nullptr;               // C null on any object
		auto *pSlot = &m_pCurrent;                 // W a pointer to the slot stored
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		(void)pSlot;
		auto fLater = [&] { return m_pCurrent; };  // C `this`, not the slot, is captured
		(void)fLater;
		CEntry *CApp::*pMember = &CApp::m_pCurrent; // W a pointer to an annotated member
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: a pointer to 'm_pCurrent', a member declared to hold entries{{.*}}
		(void)pMember;
		CState Made{{}, {}, mp_Pool.f_GetFirst()}; // W aggregate initialization of a new object (mp_Free made empty, round 324)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		CState Null{{}, {}, nullptr};              // C (mp_Free made empty, round 324)
		CState Copied = mp_State;                  // C (audit of the differential: a copy's source isn't changed) a defaulted copy of what holds the annotated members
		(void)Made;
		(void)Null;
		(void)Copied;
	}

	void f_Collections(NB::TCFree<CEntry> &_Other)
	{
		mp_Free = _Other;                          // W a whole collection from elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free = {};                              // C made empty (round 324)
		mp_Free = NB::TCFree<CEntry>{};            // C made empty
		mp_Free = NB::TCFree<CEntry>();            // C made empty
	}

	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NB::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) NB::TCIndex<CEntry *> mp_Index;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pOther = mp_Pool.f_GetFirst(); // C a default member initializer
	CState mp_State;
	CState *mp_pInternal = nullptr;
};

// The holder operations in generic code, decided on the instantiation: a
// defaulted copy of what holds an entries member is exempt only where the
// holder's type is a parameter of the function's own template substituted.
template <typename T> void fg_CopyGeneric(T &_To, T const &_From)
{
	_To = _From; // W generic code: judged at the user's call (T14) (the phase rule of mp_Pool, not this list, reports the copy) [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Pool' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
}
template <typename T> struct TCBox { T m_Value; };
template <typename T> void fg_CopyBoxed(TCBox<T> &_To, TCBox<T> const &_From)
{
	_To.m_Value = _From.m_Value; // W generic code: judged at the user's call (T14); for this list: the holder's type is a template argument of the specialization, decided by types (round 324); the phase rule of mp_Pool reports the copy [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Pool' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
}
void fg_InstantiateHolders(CState &_To, CState const &_From, TCBox<CState> &_BoxTo, TCBox<CState> const &_BoxFrom)
{
	fg_CopyGeneric(_To, _From); // C [switch R2: reported where the rule puts it]
	fg_CopyBoxed(_BoxTo, _BoxFrom); // C [switch R2: reported where the rule puts it]
}
