// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The phase rows on the lines the stopped switch found (Assignment 63 item
// 2): `// W` must warn, `// C` must stay clean, each by the definition.

#include "malterlib-actor-phase.h"

namespace std
{
	template <typename t_CType>
	void swap(t_CType &_Left, t_CType &_Right) noexcept;
	template <typename t_CType, typename t_CNew>
	t_CType exchange(t_CType &_Value, t_CNew &&_New);
	template <typename t_CIterator>
	long distance(t_CIterator _First, t_CIterator _Last);
}

struct CEntry
{
	int m_Value = 0;
};

// The fresh-key credit, per removal: a removal by the key the function made
// fresh for that collection of that object, unchanged since (also copied, in
// a lambda that copies it or refers to it); another key or another object's
// collection is reported.
template <typename t_FFunction> void fg_RunNow(t_FFunction &&_fFunction) { _fFunction(1); }
struct CFresh : CDistributedAppActor
{
	DMibActorEntries(Destroy, Owner) TCMap<CStr, CEntry> mp_Owned;
	DMibActorEntries(Owner) TCMap<CStr, CEntry> mp_Other;
	// (Assignment 81 item 4, the Owner rule's gap: each shape in a function of its own; after a removal by the key,
	// another removal from the same collection by it is reported, mal250-a81-owner-gap.cpp.)
	void f_Own()
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		mp_Owned.f_Remove(Key); // C
	}
	void f_OwnCopy()
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		auto Copy = Key;
		mp_Owned.f_Remove(Copy); // C
	}
	void f_OwnClosure()
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		auto fCleanup = [this, Key] { mp_Owned.f_Remove(Key); }; // C
		fCleanup();
	}
	void f_OwnRunNow()
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		fg_RunNow([&](int) { mp_Owned.f_Remove(Key); }); // W [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	}
	void f_OtherKey(CStr _Existing)
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		mp_Owned.f_Remove(_Existing); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		Key = _Existing;
		mp_Owned.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	}
	void f_OtherCollection(CFresh *_pOther)
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Other.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Other' is declared to never lose entries and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Other); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		_pOther->mp_Owned.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	}
};

// A collection reached through a getter that gives it to const, cast to
// non-const, and an offset into what a pointer points to.
struct CState
{
	DMibActorEntries(Destroy) TCMap<int, int> m_Items;
};
struct CGetter : CActor
{
	DMibActorEntries(Destroy) TCMap<int, int> mp_Items;
	CState *mp_pStates = nullptr;
	TCMap<int, int> const &f_Items() const { return mp_Items; }
	void f_Cast() { const_cast<TCMap<int, int> &>(f_Items()).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_Read() { (void)f_Items().f_FindEqual(1); } // C
	void f_Offset() { mp_pStates[1].m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};

// A reference or pointer member itself declared DMibActorEntries names its
// referent; a data member of the collection written from outside its class
// is its representation.
struct CFollowed : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<CStr, CEntry> mp_Map;
	DMibActorEntries(Destroy) TCMap<CStr, CEntry> &mr_Followed = mp_Map; // C
	DMibActorEntries(Destroy) TCMap<CStr, CEntry> *mp_pFollowed = nullptr;
	void f_Keep() { mp_pFollowed = &mp_Map; } // C
	void f_Clear() { mr_Followed.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mr_Followed' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_ClearPointer() { mp_pFollowed->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_pFollowed' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void f_Destroy() { mr_Followed.f_Clear(); } // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'mr_Followed' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};

// The root's own local copy has collections of its own; what an rvalue-reference parameter refers to is its caller's to
// give.
struct CCopies : CActor
{
	CState mp_State;
	DMibActorEntries(Destroy) TCMap<int, int> mp_Map;
	void f_Copy()
	{
		auto Copy = mp_State;
		Copy.m_Items.f_Clear(); // C
		[&Copy] { Copy.m_Items.f_Clear(); }(); // C
	}
};
void fg_Consume(CState &&_State) { CState Moved = fg_Move(_State); } // C

// A closure a constructor runs before it ends removes as the constructor
// does; one made where code can't run never runs.
struct CMade : CPhaseActor
{
	CState mp_State;
	CMade(int)
	{
		auto Cleanup = g_OnScopeExit / [this] { mp_State.m_Items.f_Clear(); }; // C
		auto fInit = [this] { mp_State.m_Items.f_Clear(); }; // C
		fInit();
	}
	void f_Never()
	{
		if constexpr (false)
		{
			auto fClear = [this] { mp_State.m_Items.f_Clear(); }; // C
			fClear();
		}
	}
};

// Iterators: one reassigned from another collection isn't the collection's
// there; swapped or exchanged, the other or the result is; given to a
// function of the standard library that calls nothing it is given, nothing;
// copied into an object made from it, kept there.
struct CHolder
{
	TCMap<CStr, int>::CIterator m_Iterator;
	CHolder(TCMap<CStr, int>::CIterator const &_Iterator) : m_Iterator(_Iterator) {}
};
struct CIterators : CDistributedAppActor
{
	DMibActorEntries(StopApp) TCMap<CStr, int> mp_Items;
	TCMap<CStr, int> mp_Other;
	void f_Reassigned()
	{
		auto iEntry = mp_Items.f_GetIterator();
		iEntry = mp_Other.f_GetIterator();
		iEntry.f_Remove(); // C [impl85 R3 section 10 (a re-pointed local; localIteratorNameOf: never assigned a whole new value)]
	}
	void f_Swapped()
	{
		auto iEntry = mp_Items.f_GetIterator();
		decltype(iEntry) iOther;
		std::swap(iEntry, iOther); // C
		iOther.f_Remove(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in StopApp, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_Exchanged()
	{
		auto iEntry = mp_Items.f_GetIterator();
		auto iSaved = std::exchange(iEntry, decltype(iEntry){}); // C
		iSaved.f_Remove(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in StopApp, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	}
	long f_Count() { return std::distance(mp_Items.f_GetIterator(), mp_Items.f_GetIterator()); } // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_Items' is declared to lose entries only in StopApp, but it is copied here, an iterator or view of it, into '_First', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: 'mp_Items' is declared to lose entries only in StopApp, but it is copied here, an iterator or view of it, into '_Last', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_Kept()
	{
		auto iEntry = mp_Items.f_GetIterator();
		CHolder Holder(iEntry); // W (Assignment 64: a local object made from it carries it; a removal through it is the sink) [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Items' is declared to lose entries only in StopApp, but it is copied here, an iterator or view of it, into '_Iterator', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	}
};

// An entry's element returned by a pointer to it isn't a view of the
// collection; a non-const access of an owner doesn't end what it owns.
template <typename t_CType>
struct TCLitOwner
{
	t_CType *operator->();
};
struct CEntries : CActor
{
	DMibActorEntries(Destroy) TCMap<int, int> mp_Values;
	TCLitOwner<CState> mp_pState;
	int *f_Read() { return mp_Values.f_FindEqual(1); } // C
	void f_Access() { (void)mp_pState->m_Items.f_FindEqual(1); } // C
};
