// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 55 item 1 (the second audit of the phase rule, F1 and F3): "proven harmless" is the phase rule's own walk of
// the body, with its object and each part it holds by value as the collection: what a part gives (an iterator, a view,
// a node pointer, its address) is followed as the rule follows it for an annotated member; a pointer or reference
// member that isn't to the collection itself (a node it links, another object) is no part, and a non-const use through
// it can't be followed: not proven, reported where the call needs the proof; the same from outside (F3). The audit's
// cases c2 U05-U40 and c1 I03 / I06 (an intrusive list of the configuration's neither list, here a model).

#include "malterlib-actor-phase.h"

namespace NProofWalk
{
	struct CEntry { int m_V = 0; };
	using CMap = TCMap<CStr, CEntry>;
	struct CNode { CNode *m_pNext = nullptr; CEntry m_Entry; };
	struct CColl;
	CMap *g_pStash = nullptr;
	using umint = unsigned long;

	struct CColl
	{
		CMap m_Map;
		CMap *m_pSelfMap = &m_Map;
		CNode *m_pFirst = nullptr;
		int m_nCount = 0;

		void f_IntCast() { auto i = reinterpret_cast<umint>(&m_Map); reinterpret_cast<CMap *>(i)->f_Clear(); }
		void f_ViaPointerMember() { m_pSelfMap->f_Clear(); }
		void f_ViaLocalCopyOfPointerMember() { CMap *p = m_pSelfMap; p->f_Clear(); }
		CEntry &f_Insert(CStr const &_Key) { ++m_nCount; return m_Map[_Key]; }
		CEntry *f_Find(CStr const &_Key) { return m_Map.f_FindEqual(_Key); }
		CNode &f_FirstNode() { return *m_pFirst; }
		void f_DropFirstNode() { CNode *p = m_pFirst; m_pFirst = p->m_pNext; delete p; }
		void f_DropFirstNodeDirect() { delete m_pFirst; m_pFirst = nullptr; }
		void f_DropHead() { if (m_pFirst) m_pFirst = m_pFirst->m_pNext; }
		DMibRemovesNoEntries void f_DeclaredOk() { (void)m_Map["x"]; ++m_nCount; }
		DMibRemovesNoEntries void f_DeclaredGivesAway() { g_pStash = &m_Map; } // W: gives its part's address away
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'f_DeclaredGivesAway' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but its body can't be proven not to{{.*}}
		DMibRemovesNoEntries void f_DeclaredViaPointer() { m_pSelfMap->f_Clear(); } // W: removes through a pointer member
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'f_DeclaredViaPointer' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but its body can't be proven not to{{.*}}
		DMibRemovesNoEntries void f_DeclaredIterator() { auto It = m_Map.f_GetIterator(); It.f_Remove(); } // W: its part's iterator removes
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'f_DeclaredIterator' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but its body removes from it{{.*}}
		void f_StorePartAddr() { g_pStash = &m_Map; }
		void f_PartIterator() { auto It = m_Map.f_GetIterator(); if (It) It.f_Remove(); }
		void f_PartView() { for (auto It = m_Map.f_Entries().f_GetIterator(); It;) It.f_Remove(); }
		void f_PartIteratorRead() { for (auto It = m_Map.f_GetIterator(); It; ++It) (void)*It; }
		void f_Recurse(int _n) { if (_n) f_Recurse(_n - 1); }
	};

	// An intrusive list as Malterlib_Intrusive_DoublyLinkedList.h links its entries, of neither list of the
	// configuration: its functions are proven from their bodies, and the links they follow are pointers.
	struct CLink
	{
		CLink *m_pNext = this;
		CLink *m_pPrev = this;
		void f_UnlinkLinked() { m_pPrev->m_pNext = m_pNext; m_pNext->m_pPrev = m_pPrev; m_pNext = this; m_pPrev = this; }
		bool f_IsLinked() const { return m_pNext != this; }
	};
	struct CLinked { CLink m_Link; int m_V = 0; };
	struct CIntrusive
	{
		CLink m_Link;
		// Unlinks the first entry, by a name RemovingMethods doesn't list.
		CLinked *f_UnsafePop()
		{
			CLink *pNext = m_Link.m_pNext;
			if (pNext == &m_Link)
				return nullptr;
			pNext->f_UnlinkLinked();
			return reinterpret_cast<CLinked *>(pNext);
		}
		CLinked *f_GetFirst() { return m_Link.m_pNext == &m_Link ? nullptr : reinterpret_cast<CLinked *>(m_Link.m_pNext); }
		bool f_IsEmpty() const { return !m_Link.f_IsLinked(); }
		// Moves the entries from _pFirst to _pLast, of any list, into this one.
		void f_SplitInto(CLinked *_pFirst, CLinked *_pLast);
	};

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) CColl mp_Coll;
		DMibActorEntries(Destroy) CIntrusive mp_Intrusive;
		CIntrusive mp_OtherIntrusive;

		void f_U05() { mp_Coll.f_IntCast(); } // W: its part through an integer round trip
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is given away here, to 'f_IntCast', where the check can't follow it{{.*}}
		void f_U07() { mp_Coll.f_ViaPointerMember(); } // W: through a pointer member to its own part
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is given away here, to 'f_ViaPointerMember', where the check can't follow it{{.*}}
		void f_U08() { mp_Coll.f_ViaLocalCopyOfPointerMember(); } // W: through a local copy of that pointer member
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is given away here, to 'f_ViaLocalCopyOfPointerMember', where the check can't follow it{{.*}}
		void f_U09() { mp_Coll.f_Insert("a").m_V = 1; } // C: insertion into its part, a count of its own
		void f_U11() { if (auto *p = mp_Coll.f_Find("a")) p->m_V = 1; } // C: a lookup of its part
		void f_U12() { mp_Coll.f_FirstNode().m_pNext = nullptr; } // W: a node it links, returned by reference
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is given away here, to 'f_FirstNode', where the check can't follow it{{.*}}
		void f_U13() { mp_Coll.f_DropFirstNode(); } // W: deletes a node it links, through a local
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is given away here, to 'f_DropFirstNode', where the check can't follow it{{.*}}
		void f_U14() { mp_Coll.f_DropFirstNodeDirect(); } // W: deletes a node it links
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is given away here, to 'f_DropFirstNodeDirect', where the check can't follow it{{.*}}
		void f_U14b() { mp_Coll.f_DropHead(); } // W: unlinks a node it links, keeping the next one's address
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Coll' is given away here, to 'f_DropHead', where the check can't follow it{{.*}}
		void f_U18() { mp_Coll.f_DeclaredOk(); } // C: declared, its body proven
		void f_U20() { mp_Coll.f_DeclaredGivesAway(); } // C here: declared, its false declaration reported at its body
		void f_U28() { mp_Coll.f_StorePartAddr(); } // W: stores its part's address in a global
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is given away here, to 'f_StorePartAddr', where the check can't follow it{{.*}}
		void f_U36() { mp_Coll.f_PartIterator(); } // W: an iterator of its part removes
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is declared to lose entries only in Destroy, but is changed here in 'f_U36'{{.*}}
		void f_U37() { mp_Coll.f_PartView(); } // W: a view of its part removes
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is declared to lose entries only in Destroy, but is changed here in 'f_U37'{{.*}}
		void f_U37b() { mp_Coll.f_PartIteratorRead(); } // C: an iterator of its part only reads
		void f_U39() { mp_Coll.m_pSelfMap->f_Clear(); } // W: its pointer member used from outside (F3)
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is given away here where the check can't follow it{{.*}}
		void f_U40() { delete mp_Coll.m_pFirst; } // W: its node pointer member deleted from outside (F3)
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is given away here where the check can't follow it{{.*}}
		void f_U41() { if (mp_Coll.m_pFirst && mp_Coll.m_pFirst->m_Entry.m_V) mp_Coll.m_nCount = 0; } // W: only its count written
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'mp_Coll' is declared to lose entries only in Destroy, but is changed here in 'f_U41'{{.*}}
		void f_U42() { (void)(mp_Coll.m_pFirst != nullptr); (void)mp_Coll.m_pFirst->m_Entry.m_V; } // C: its pointer member only read
		void f_U43() { mp_Coll.f_Recurse(2); } // W: a function its own proof reaches again isn't proven
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is given away here, to 'f_Recurse', where the check can't follow it{{.*}}
		void f_I03() { (void)mp_Intrusive.f_UnsafePop(); } // W: unlinks an entry by a name the list doesn't have
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Intrusive' is given away here, to 'f_UnsafePop', where the check can't follow it{{.*}}
		void f_I06() { mp_OtherIntrusive.f_SplitInto(mp_Intrusive.f_GetFirst(), mp_Intrusive.f_GetFirst()); } // W: its entries given to another list
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'mp_Intrusive' is given away here, to 'f_GetFirst', where the check can't follow it{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: 'mp_Intrusive' is given away here, to 'f_GetFirst', where the check can't follow it{{.*}}
		void f_I12() { (void)mp_Intrusive.f_IsEmpty(); } // C: a const member function
	};
}
