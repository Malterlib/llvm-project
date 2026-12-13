// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,WALK %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: off}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs
// (Assignment 60 item 3: the phase rows, sink 7, report the same lines.)

// Assignment 57 item 4 (the fourth audit, P1): a list's function that unlinks an entry it is given from whatever list
// holds it (EntryUnlinkingMethods: TCLinkedList's f_InsertAfter / f_InsertBefore given an entry pointer, f_Remove /
// f_Extract given an entry) names no annotated list, but removes from the one the entry is in. The entry obtained from
// a walked member (in the same expression, or through unchanged locals) is a removal from that member; from the
// receiving list itself, a move within it; from a list whose entries aren't judged, nothing; from what can't be told (a
// parameter), by type: a removal from every walked member of the receiving list's class. Lines marked // W must warn,
// // C must stay clean.

#include "malterlib-actor-phase.h"

namespace NUnlinking
{
	template <typename t_CData>
	struct TCLinkedList
	{
		struct CIterator
		{
			t_CData *f_GetCurrent() const;
			explicit operator bool () const;
			void operator ++ ();
		};
		struct CNodeHandle
		{
		};
		t_CData &f_GetFirst();
		t_CData &f_GetLast();
		CIterator f_GetIterator();
		t_CData &f_InsertAfter(t_CData *_pToInsert, CIterator const &_InsertAfter);
		t_CData &f_InsertAfter(t_CData const *_pToInsert, t_CData const &_InsertAfter);
		t_CData &f_InsertAfter(t_CData const &_ToInsert, t_CData const &_InsertAfter);
		t_CData &f_InsertBefore(t_CData *_pToInsert, t_CData const &_InsertBefore);
		t_CData &f_InsertFirst(t_CData &_ToInsert);
		void f_Remove(t_CData &_Member);
		CNodeHandle f_Extract(t_CData &_Member);
	};

	struct CEntry
	{
		int m_Value = 0;
	};

	struct CApp : NMib::NConcurrency::CActor
	{
		DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_List;
		DMibActorEntries() TCLinkedList<CEntry> mp_Pool;
		TCLinkedList<CEntry> mp_Scratch;

		void f_Reference() { CEntry &Entry = mp_List.f_GetFirst(); mp_Scratch.f_InsertAfter(&Entry, mp_Scratch.f_GetIterator()); } // W: L01
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'mp_List' is declared to lose entries only in Destroy, but is {{.*}}
		void f_Pointer() { CEntry *pEntry = &mp_List.f_GetLast(); mp_Scratch.f_InsertBefore(pEntry, mp_Scratch.f_GetFirst()); } // W: L02
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_List' is declared to lose entries only in Destroy, but is {{.*}}
		void f_ConstPointer() { CEntry const *pEntry = &mp_List.f_GetFirst(); mp_Scratch.f_InsertAfter(pEntry, mp_Scratch.f_GetFirst()); } // W: L03
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'mp_List' is declared to lose entries only in Destroy, but is {{.*}}
		void f_OtherRemove() { mp_Scratch.f_Remove(mp_List.f_GetFirst()); } // W: L04, freed by the other list
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_List' is declared to lose entries only in Destroy, but is {{.*}}
		void f_OtherExtract() { (void)mp_Scratch.f_Extract(mp_Pool.f_GetFirst()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_Pool' is declared to never lose entries, but is changed h{{.*}}
		void f_Iterator() { auto It = mp_List.f_GetIterator(); mp_Scratch.f_InsertAfter(It.f_GetCurrent(), mp_Scratch.f_GetFirst()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_List' is declared to lose entries only in Destroy, but is {{.*}}
		void f_Retire(CEntry *_pEntry) { mp_Scratch.f_InsertAfter(_pEntry, mp_Scratch.f_GetFirst()); } // W: by type, both (chain C)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_List' is declared to lose entries only in Destroy, but is {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'mp_Pool' is declared to never lose entries, but is changed h{{.*}}
		DMibActorPhase(Destroy) void f_RetireInPhase(CEntry &_Entry) { mp_Scratch.f_Remove(_Entry); } // W (walk): by type, mp_Pool only
// (Assignment 79, the second audit's F7: in the rows, the receiving list's own removing function given an entry that can't
// be told removes from that list only, mp_Scratch, not judged; the walk keeps the by-type report.)
// CHECK-MESSAGES-WALK: :[[@LINE-3]]:66: warning: 'mp_Pool' is declared to never lose entries, but is changed h{{.*}}

		void f_Reorder() { mp_List.f_InsertAfter(&mp_List.f_GetLast(), mp_List.f_GetFirst()); } // C: within the same list
		void f_ReorderLocal() { CEntry *pEntry = &mp_Pool.f_GetFirst(); mp_Pool.f_InsertAfter(pEntry, mp_Pool.f_GetLast()); } // C: N09
		void f_Scratch() { mp_Scratch.f_InsertAfter(&mp_Scratch.f_GetFirst(), mp_Scratch.f_GetLast()); } // C
		// (Assignment 76, U5) An entry that can't be told unlinked into a walked member of the own object: if it was in
		// it, a move within it; the class's other walked members lose it (the real-code edit audit's N09).
		void f_RetireIntoPool(CEntry *_pEntry) { mp_Pool.f_InsertAfter(_pEntry, mp_Pool.f_GetLast()); } // W: mp_List only
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_List' is declared to lose entries only in Destroy, but is {{.*}}
		void f_KnownOther(TCLinkedList<CEntry> &_Other) { mp_Scratch.f_Remove(_Other.f_GetFirst()); } // C: of a list whose entries aren't judged
		void f_Copy() { mp_Scratch.f_InsertAfter(mp_List.f_GetFirst(), mp_Scratch.f_GetFirst()); } // C: by reference to const, a copy
		void f_CopyFirst() { mp_Scratch.f_InsertFirst(mp_List.f_GetFirst()); } // C: a copy
		// (Assignment 75) What can't be told among what can: the receiving list's own entry or a parameter's, by type.
		void f_Mixed(CEntry *_pEntry, bool _bOwn) { CEntry *pEntry = _bOwn ? &mp_Scratch.f_GetFirst() : _pEntry; mp_Scratch.f_InsertAfter(pEntry, mp_Scratch.f_GetFirst()); } // W: by type, both
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'mp_List' is declared to lose entries only in Destroy, but is {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:108: warning: 'mp_Pool' is declared to never lose entries, but is changed h{{.*}}
	};
}
