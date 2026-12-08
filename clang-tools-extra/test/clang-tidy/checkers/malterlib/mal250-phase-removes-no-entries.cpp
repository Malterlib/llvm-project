// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The phase rule's closed list: a non-const member function called on a DMibActorEntries collection that no name
// list or result kind decides is proven harmless from its SEEN body, or else reported where it is called. A user's own
// collection class whose member functions are defined in another unit can declare one DMibRemovesNoEntries ("removes
// no entry of its object and gives no non-const view of it away"): credited at the calls that see no body, verified
// by the same proof where the body is seen (a report at the declaration when it can't be proven), and a misuse where
// it can't mean anything.

#include "malterlib-actor-phase.h"

namespace NRemovesNoEntries
{
	struct CEntry { int m_Value = 0; };
	struct CNode { CNode *m_pNext = nullptr; CEntry m_Entry; };

	// Member functions defined in another unit (no body here).
	struct CBag
	{
		DMibRemovesNoEntries CEntry *f_Find(int _Key);
		DMibRemovesNoEntries CEntry &f_Add(int _Key);
		CEntry *f_Lookup(int _Key); // not declared: unclassifiable here
		void f_Clear();
		CEntry *f_Get(int _Key) const;
	};

	// Bodies seen: verified. Assignment 55 item 1: a node reached through a pointer member is no part of the object, and
	// what is changed or handed out through it can't be followed: linking a node and returning a pointer into one aren't
	// proven (the old proof read a node pointer as a value).
	struct CList
	{
		CNode *mp_pFirst = nullptr;
		int mp_nCount = 0;

		DMibRemovesNoEntries CEntry &f_InsertFirst(CNode &_Node)
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'f_InsertFirst' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but its body can't be proven not to{{.*}}
		{
			_Node.m_pNext = mp_pFirst;
			mp_pFirst = &_Node;
			++mp_nCount;
			return _Node.m_Entry;
		}
		DMibRemovesNoEntries CEntry *f_FindFirst()
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'f_FindFirst' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but its body can't be proven not to{{.*}}
		{
			return mp_pFirst ? &mp_pFirst->m_Entry : nullptr;
		}
		// Calls one that is declared so.
		DMibRemovesNoEntries CEntry *f_FindOrInsert(CNode &_Node)
		{
			if (CEntry *pFound = f_FindFirst())
				return pFound;
			return &f_InsertFirst(_Node);
		}
		void f_RemoveFirst()
		{
			if (mp_pFirst)
				mp_pFirst = mp_pFirst->m_pNext;
		}
		DMibRemovesNoEntries void f_Prune() // W: its body removes
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'f_Prune' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but its body removes from it{{.*}}
		{
			f_RemoveFirst();
		}
		DMibRemovesNoEntries void f_Reset() // W: its body assigns a part
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'f_Reset' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but its body removes from it{{.*}}
		{
			CList Empty;
			*this = Empty;
		}
		DMibRemovesNoEntries void f_Publish(); // its body (below, reported there) keeps the object where the check can't follow it
		// Removes, but declared so on a later declaration only.
		void f_Late();
		// Misuses, credited nowhere.
		DMibRemovesNoEntries CEntry *f_Peek() const; // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'f_Peek' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but it is a const member function, which can't change its object anyway, which is a misuse{{.*}}
		DMibRemovesNoEntries static CList *f_Default(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'f_Default' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but it is called on no object, which is a misuse{{.*}}
		DMibRemovesNoEntries virtual CEntry *f_Hook(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'f_Hook' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but it is virtual, and a call of it can run an override{{.*}}
		DMibRemovesNoEntries void f_RemoveAll(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'f_RemoveAll' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but its name is one of RemovingMethods{{.*}}
		DMibRemovesNoEntries CList() = default; // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'CList' is declared DMibRemovesNoEntries, but has no body of its own to verify, being defaulted or deleted{{.*}}
	};

	CList *g_pPublished = nullptr;
	void CList::f_Publish()
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'f_Publish' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but its body can't be proven not to{{.*}}
	{
		g_pPublished = this;
	}
	DMibRemovesNoEntries void CList::f_Late() // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'f_Late' is declared to remove no entry of its object (DMibRemovesNoEntries) here, but not where it is first declared{{.*}}
	{
		f_RemoveFirst();
	}

	DMibRemovesNoEntries int g_Count = 0; // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'g_Count' is declared with an annotation ('malterlib-removes-no-entries') on a declaration kind it isn't for{{.*}}
	DMibRemovesNoEntries void fg_Free(CBag &_Bag); // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'fg_Free' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but it is called on no object, which is a misuse{{.*}}

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) CBag mp_Bag;
		DMibActorEntries(Destroy) CList mp_List;
		CEntry *mp_pCur = nullptr;
		CNode mp_Node;

		void f_Normal()
		{
			mp_pCur = mp_Bag.f_Find(1); // C: declared, credited without a body
			mp_pCur = &mp_Bag.f_Add(2); // C
			mp_pCur = mp_Bag.f_Lookup(3); // W: neither declared nor seen
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_Bag' is given away here, to 'f_Lookup', where the check can't follow it{{.*}}
			mp_pCur = mp_Bag.f_Get(4); // C: const
			mp_Bag.f_Clear(); // W: removing
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Bag' is declared to lose entries only in Destroy{{.*}}
			mp_pCur = &mp_List.f_InsertFirst(mp_Node); // C: declared and verified
			mp_pCur = mp_List.f_FindFirst(); // C
			mp_pCur = mp_List.f_FindOrInsert(mp_Node); // C
			mp_List.f_Prune(); // W: a body that calls a removing member function on its object removes, whatever it is declared
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_List' is declared to lose entries only in Destroy{{.*}}
			mp_List.f_Publish(); // C here: credited by the declaration, which is reported where its body is
			mp_List.f_Late(); // W: declared on a later declaration only, so its body is the proof
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_List' is declared to lose entries only in Destroy{{.*}}
			mp_pCur = mp_List.f_Peek(); // C: const
			mp_pCur = mp_List.f_Hook(); // W: virtual, the misuse credits nothing
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_List' is given away here, to 'f_Hook', where the check can't follow it{{.*}}
			mp_List.f_RemoveAll(); // W: removing by name
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_List' is declared to lose entries only in Destroy{{.*}}
		}

		DMibActorPhase(Destroy) void f_Destroy()
		{
			mp_Bag.f_Clear(); // C: its phase
			mp_List.f_RemoveAll(); // C
		}
	};
}
