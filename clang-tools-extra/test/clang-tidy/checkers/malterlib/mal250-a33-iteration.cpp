// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 33, item 3 (CONTRACTS.md §2.3 "Usability on real actors", P4a and P4b; the new engine only).
// P4a: an iterator of Member itself, when Member is a declared owner (it owns its nodes: an element leaves it only by a
// member function of Member, which the phase rule judges), made on the object path by Member's own iterator form, in a
// local whose every store is such a making (no address taken, nothing else writes it), used only by the closed list
// (a test, `++`, `--`, `f_Next`, `f_Prev`, `*`, `->`, a conversion to the element, `f_GetCurrent`,
// `f_GetIterator() const` giving another such iterator, `f_Remove`; not any const member function, after the audit of
// the refinements: mal250-a33-audit-fixes.cpp): what it designates is an entry.
// The range-for over Member through the free `begin(&&)` that gives Member's own iterator form (the real TCMap) alike.
// P4b: the loop variable, by value, of a range-for over a pointer-form collection annotated alike whose free `begin`
// gives its own iterator form holds a stored pointer (the all-stores rule on the loop variable).
// P4c, unchanged: an iterator of a SECONDARY intrusive collection, or of an intrusive Member (a call in the loop body
// can relink the element it is at into another list, and the step then walks that list).
// The wrong programs stay reported by both engines.
#include "malterlib-actor-phase.h"

namespace NA33Iteration
{
	struct CEntry
	{
		int m_Value = 0;
		CIntrusiveTestLink m_Link;
	};

	struct CIteratorEndSentinel
	{
		template <typename tf_CIterator>
		friend bool operator == (tf_CIterator &_Iterator, CIteratorEndSentinel const &);
	};

	// As Malterlib7's TCMap (a declared owner: NodeStableContainers TCMap): its iterator converts to the element and
	// has no operator *; it is iterated through the free begin(&&) giving f_GetIterator().
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		using CKey = t_CKey;
		using CValue = t_CValue;
		using value_type = t_CValue;
		struct CIterator
		{
			explicit operator bool () const;
			operator t_CValue * () const;
			t_CValue *operator -> () const;
			t_CValue *f_GetCurrent() const;
			CIterator f_GetIterator() const;
			void operator ++ ();
			void operator -- ();
			void f_Next();
			void f_Prev();
			void f_Remove();
			void f_Repoint(TCMap &_Map);
			CIterator &operator = (TCMap &_Map);
		};
		CIterator f_GetIterator();
		template <typename tf_CKey>
		t_CValue *f_FindEqual(tf_CKey &&_Key);
	};

	// Not a declared owner: an intrusive list (it links what it is given).
	template <typename t_CValue>
	struct DMibIntrusiveCollection TCIntrusiveList
	{
		using value_type = t_CValue;
		struct CIterator
		{
			explicit operator bool () const;
			operator t_CValue * () const;
			t_CValue *f_GetCurrent() const;
			void operator ++ ();
		};
		CIterator f_GetIterator();
		t_CValue *f_GetFirst();
		void f_Insert(t_CValue &_Value);
		void f_InsertFirst(t_CValue &_Value);
	};

	template <typename tf_CContainer>
	auto begin(tf_CContainer &&_Container) -> decltype(_Container.f_GetIterator());
	template <typename tf_CContainer>
	CIteratorEndSentinel end(tf_CContainer &&_Container);

	// A container whose free begin gives what isn't its own iterator form.
	struct CForeignIterator
	{
		explicit operator bool () const;
		CEntry *operator * () const;
		void operator ++ ();
	};
	template <typename t_CValue>
	struct TCOdd
	{
		using value_type = t_CValue;
	};
	template <typename t_CValue>
	CForeignIterator begin(TCOdd<t_CValue> &_Container);
	template <typename t_CValue>
	CIteratorEndSentinel end(TCOdd<t_CValue> &_Container);

	void fg_Repoint(TCMap<int, CEntry>::CIterator &_Iter);
	void fg_Keep(TCMap<int, CEntry>::CIterator *_pIter);

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Map;
		DMibActorEntries(Destroy) TCIntrusiveList<CEntry> mp_Linked;
		DMibActorEntriesOf(mp_Map) TCMap<int, CEntry *> mp_ByOrder;
		DMibActorEntriesOf(mp_Map) TCOdd<CEntry *> mp_Odd;
		DMibActorEntriesOf(mp_Map) TCIntrusiveList<CEntry> mp_Queue;
		DMibActorEntriesOf(mp_Map) CEntry *mp_pCur = nullptr;
		DMibActorEntriesOf(mp_Linked) CEntry *mp_pLinked = nullptr;
		TCMap<int, CEntry> mp_Unannotated;

		void fp_Use(DMibActorEntriesOf(mp_Map) CEntry &_Entry);
		void fp_UsePointer(DMibActorEntriesOf(mp_Map) CEntry *_pEntry);
		void fp_UseLinked(DMibActorEntriesOf(mp_Linked) CEntry &_Entry);

		// P4a: Member's own iterators.
		void f_Iterators()
		{
			for (auto Iter = mp_Map.f_GetIterator(); Iter; ++Iter)
			{
				fp_Use(*Iter); // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:12: warning: '_Entry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but {{.*}}
				fp_UsePointer(Iter.f_GetCurrent()); // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:19: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
				mp_pCur = Iter; // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
				fp_Use(*Iter.operator ->()); // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:12: warning: '_Entry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but {{.*}}
			}
			for (auto Iter = mp_Map.f_GetIterator(); Iter; Iter.f_Next())
				fp_Use(*Iter); // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:12: warning: '_Entry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but {{.*}}
			auto Back = mp_Map.f_GetIterator();
			--Back;
			Back.f_Prev();
			fp_UsePointer(Back); // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Copied = Back;
			fp_UsePointer(Copied); // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Again = Back.f_GetIterator();
			fp_UsePointer(Again); // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
		}
		void f_Remove()
		{
			for (auto Iter = mp_Map.f_GetIterator(); Iter;)
			{
				fp_Use(*Iter); // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:12: warning: '_Entry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but {{.*}}
				Iter.f_Remove();
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:5: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:5: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
			}
		}
		void f_RangeFor()
		{
			for (auto &Entry : mp_Map)
				fp_Use(Entry); // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:12: warning: '_Entry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but {{.*}}
			for (CEntry &Entry : mp_Map)
				mp_pCur = &Entry; // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
		}

		// P4b: a range-for by value over a pointer-form collection annotated alike.
		void f_PointerForm()
		{
			for (CEntry *pEntry : mp_ByOrder)
				mp_pCur = pEntry; // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			for (auto *pEntry : mp_ByOrder)
				fp_UsePointer(pEntry); // W-old
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:19: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
		}

		// What stays reported.
		void f_IteratorsWrong(CApp &_Other, CEntry *_pForeign)
		{
			auto Iter = mp_Map.f_GetIterator();
			Iter = _Other.mp_Map.f_GetIterator();
			fp_UsePointer(Iter); // W: re-pointed
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Reset = mp_Map.f_GetIterator();
			Reset = _Other.mp_Map;
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:4: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:4: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
			fp_UsePointer(Reset); // W: re-pointed at another map
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Moved = mp_Map.f_GetIterator();
			Moved.f_Repoint(_Other.mp_Map);
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:4: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:4: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
			fp_UsePointer(Moved); // W: a member function that re-points it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Other = _Other.mp_Map.f_GetIterator();
			fp_UsePointer(Other); // W: another object's Member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Unannotated = mp_Unannotated.f_GetIterator();
			fp_UsePointer(Unannotated); // W: a map that isn't Member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Given = mp_Map.f_GetIterator();
			fg_Repoint(Given);
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:4: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:4: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
			fp_UsePointer(Given); // W: given by non-const reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Kept = mp_Map.f_GetIterator();
			fg_Keep(&Kept);
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:12: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:12: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_{{.*}}
			fp_UsePointer(Kept); // W: its address taken
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Captured = mp_Map.f_GetIterator();
			[&] { Captured = _Other.mp_Map.f_GetIterator(); }();
			fp_UsePointer(Captured); // W: re-pointed in a lambda
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto &Alias = Captured;
			Alias = _Other.mp_Map.f_GetIterator();
			fp_UsePointer(Alias); // W: through a reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Maybe = _pForeign ? mp_Map.f_GetIterator() : _Other.mp_Map.f_GetIterator();
			fp_UsePointer(Maybe); // W: a conditional with another object's
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			auto Copy = Other.f_GetIterator();
			fp_UsePointer(Copy); // W: a copy of another object's
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_pEntry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
		}
		void f_RangeForWrong(CApp &_Other, CEntry *_pForeign)
		{
			for (auto &Entry : _Other.mp_Map)
				fp_Use(Entry); // W: another object's Member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:12: warning: '_Entry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:12: warning: '_Entry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but {{.*}}
			for (auto &Entry : mp_Unannotated)
				fp_Use(Entry); // W: a map that isn't Member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:12: warning: '_Entry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:12: warning: '_Entry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but {{.*}}
		}
		void f_PointerFormWrong(CApp &_Other, CEntry *_pForeign)
		{
			for (CEntry *pEntry : mp_ByOrder)
			{
				pEntry = _pForeign;
				mp_pCur = pEntry; // W: the loop variable re-assigned
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			}
			for (CEntry *pEntry : _Other.mp_ByOrder)
				mp_pCur = pEntry; // W: another object's collection
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
			for (CEntry *pEntry : mp_Odd)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:26: warning: 'mp_Odd' is declared to hold entries of 'mp_Map' (DMibActorEntriesOf), but is ch{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:26: warning: 'mp_Odd' is declared to hold entries of 'mp_Map' (DMibActorEntriesOf), but is ch{{.*}}
				mp_pCur = pEntry; // W: a begin that isn't its own iterator form
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but{{.*}}
		}

		// P4c: an intrusive Member, a secondary intrusive collection.
		void f_Intrusive(CEntry &_Foreign)
		{
			TCIntrusiveList<CEntry> Local;
			Local.f_Insert(_Foreign);
			for (auto Iter = mp_Linked.f_GetIterator(); Iter; ++Iter)
			{
				fp_UseLinked(*Iter); // W: an intrusive Member (the relink below)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:18: warning: '_Entry' is declared to point to an entry of 'mp_Linked' (DMibActorEntriesOf), b{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:18: warning: '_Entry' is declared to point to an entry of 'mp_Linked' (DMibActorEntriesOf), b{{.*}}
				Local.f_InsertFirst(*Iter);
			}
			for (auto Iter = mp_Queue.f_GetIterator(); Iter; ++Iter)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:21: warning: 'mp_Queue' is declared to hold entries of 'mp_Map' (DMibActorEntriesOf), but is {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:21: warning: 'mp_Queue' is declared to hold entries of 'mp_Map' (DMibActorEntriesOf), but is {{.*}}
			{
				fp_Use(*Iter); // W: a secondary intrusive collection
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:12: warning: '_Entry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:12: warning: '_Entry' is declared to point to an entry of 'mp_Map' (DMibActorEntriesOf), but {{.*}}
				Local.f_InsertFirst(*Iter);
			}
		}
	};
}
