// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 83 item 1 (the coordinator's decision): linking a node's
// intrusive link into an intrusive collection is an addition to that
// collection, not a removal from the collection that owns the node. The
// framework's TCDLinkList (DMibIntrusiveCollection) finds a node's link from
// the node's address by its offset, a conversion of the node to bytes in its
// base's code: a function of an intrusive collection's own class, called on
// such a collection, only links what it is given (ESilent::IntrusiveLinks).
// The same code on a list that isn't declared DMibIntrusiveCollection is
// judged as any callee that converts what it is given. (impl82, the coordinator's decision (b)2) The linking member
// is declared DMibUnlinksEntry: an entry of mp_Pool (an accessor's or a member's declared DMibActorEntriesOf(mp_Pool),
// one taken from mp_Pool) linked into another list is mp_Pool's removal, judged by authority; linked into a member of
// the same object declared DMibActorEntriesOf(mp_Pool), whose entries are mp_Pool's, it stays. W: reported, C: not.
#include "malterlib-actor-phase.h"
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult2(DMibReturnsPart() t_CObject const &_Object);
namespace NA83
{
	struct CLink
	{
		CLink *m_pNext = nullptr;
	};
	// As the framework's TCDLinkListAggregate: the link of a node is found from the node's address by its offset.
	template <typename t_CData, unsigned long t_Offset>
	struct TCLinkListAggregate
	{
		CLink *m_pFirst = nullptr;
		static CLink *fs_LinkFromMember(t_CData *_pMember) { return (CLink *)(((unsigned char *)_pMember) + t_Offset); }
		static t_CData *fs_MemberFromLink(CLink *_pLink) { return (t_CData *)(((unsigned char *)_pLink) - t_Offset); }
		void f_InsertLast(DMibUnlinksEntry t_CData *_pToInsert)
		{
			CLink *pLink = fs_LinkFromMember(_pToInsert);
			pLink->m_pNext = m_pFirst;
			m_pFirst = pLink;
		}
		t_CData *f_GetFirst() const { return m_pFirst ? fs_MemberFromLink(m_pFirst) : nullptr; }
	};
	template <typename t_CData, unsigned long t_Offset>
	struct DMibIntrusiveCollection TCLinkList final : TCLinkListAggregate<t_CData, t_Offset>
	{
	};
	template <typename t_CData, unsigned long t_Offset>
	struct TCPlainLinkList final : TCLinkListAggregate<t_CData, t_Offset>
	{
	};
}
template <typename T> struct TCPool
{
	T &f_InsertLast() { return fg_ModelResult2<T &>(*this); }
	T *f_GetFirst() { return fg_ModelResult2<T *>(*this); }
};
// An intrusive collection that is listed (NodeStableContainers) too, so that a list can be declared to hold its entries.
template <typename t_CData>
struct DMibEntryContainer(t_CData) DMibIntrusiveCollection TCRing83
{
	DMibAddsEntry t_CData &f_InsertAfter(DMibUnlinksEntry t_CData *_pToInsert, t_CData *_pAfter);
	DMibGivesEntry t_CData *f_GetFirst();
};
// An owning list that moves a node still in another list of its kind into itself, as the framework's TCLinkedList: its
// f_InsertAfter unlinks what it is given from whichever list it is in.
template <typename t_CData>
struct DMibEntryContainer(t_CData) TCNodeList83
{
	DMibAddsEntry t_CData &f_InsertAfter(DMibUnlinksEntry t_CData *_pToInsert, t_CData *_pAfter);
	DMibGivesEntry t_CData *f_GetFirst();
};
struct CEntry
{
	int m_Value = 0;
	NA83::CLink m_FreeLink;
};
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntries(Destroy) TCPool<CEntry> mp_OtherPool;
	DMibActorEntriesOf(mp_Pool) NA83::TCLinkList<CEntry, __builtin_offsetof(CEntry, m_FreeLink)> mp_Free;
	NA83::TCPlainLinkList<CEntry, __builtin_offsetof(CEntry, m_FreeLink)> mp_Plain;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pLast = nullptr;
	DMibActorEntriesOf(mp_Pool) CEntry *fp_FirstFree() { return mp_Free.f_GetFirst(); }
	DMibActorEntries(Destroy) TCNodeList83<CEntry> mp_Nodes;
	TCNodeList83<CEntry> mp_NodesOther;
	DMibActorEntriesOf(mp_Nodes) TCNodeList83<CEntry> mp_NodesHeld;
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_NodesHeld' is declared to hold entries of 'mp_Nodes' (DMibActorEntriesOf), but it holds elements of 'mp_Nodes' by value, which are its own, not entries of 'mp_Nodes'
	DMibActorEntries(Destroy) TCRing83<CEntry> mp_Chain;
	DMibActorEntriesOf(mp_Chain) NA83::TCLinkList<CEntry, __builtin_offsetof(CEntry, m_FreeLink)> mp_Held;

	void f_Link()
	{
		mp_Free.f_InsertLast(fp_FirstFree()); // C
		mp_Free.f_InsertLast(mp_pLast); // C
		mp_Free.f_InsertLast(&mp_Pool.f_InsertLast()); // C
		mp_Plain.f_InsertLast(fp_FirstFree()); // W: mp_Pool owns its entries; mp_Plain holds a view of one and isn't declared so [impl88]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Plain' is given an entry of 'mp_Pool' but isn't declared DMibActorEntriesOf(mp_Pool), so what it holds isn't verified when 'mp_Pool' loses it (names rule N1d)
		mp_Plain.f_InsertLast(mp_pLast); // W: the same, of the entry a member declared an entry of mp_Pool holds [impl88; before: mp_Pool's removal]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Plain' is given an entry of 'mp_Pool' but isn't declared DMibActorEntriesOf(mp_Pool), so what it holds isn't verified when 'mp_Pool' loses it (names rule N1d)
		mp_Plain.f_InsertLast(&mp_Pool.f_InsertLast()); // W: also an entry of mp_Pool taken here
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Plain' is given an entry of 'mp_Pool' but isn't declared DMibActorEntriesOf(mp_Pool), so what it holds isn't verified when 'mp_Pool' loses it (names rule N1d)
		mp_Free.f_InsertLast(&mp_OtherPool.f_InsertLast()); // W: an entry of mp_OtherPool, which mp_Free isn't declared to hold
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Free' is given an entry of 'mp_OtherPool' but isn't declared DMibActorEntriesOf(mp_OtherPool), so what it holds isn't verified when 'mp_OtherPool' loses it (names rule N1d)
// CHECK-MESSAGES: :[[@LINE-2]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an entry of 'mp_Pool', or null
	}
	// (impl88) Linking an entry of an owning collection doesn't take it out of the collection, so the list's holding it is
	// reported at the list, with or without the authority of the phases of the collection.
	DMibActorPhase(Destroy) void f_LinkInPhase()
	{
		mp_Free.f_InsertLast(fp_FirstFree()); // C
		mp_Plain.f_InsertLast(fp_FirstFree()); // W: authority doesn't make the holder declared [impl88; C before]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Plain' is given an entry of 'mp_Pool' but isn't declared DMibActorEntriesOf(mp_Pool), so what it holds isn't verified when 'mp_Pool' loses it (names rule N1d)
	}
	// An intrusive collection (declared DMibIntrusiveCollection) loses an entry that is linked elsewhere, whatever the list it
	// is linked into is declared: its removal, judged by the authority. Linked within the collection it was taken from, it stays.
	void f_Chain()
	{
		mp_Chain.f_InsertAfter(mp_Chain.f_GetFirst(), mp_Chain.f_GetFirst()); // C: within the same list
		mp_Held.f_InsertLast(mp_Chain.f_GetFirst()); // W: mp_Chain loses it, though mp_Held is declared DMibActorEntriesOf(mp_Chain)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Chain' is declared to lose entries only in Destroy, but it loses an entry to 'f_InsertLast', which unlinks it from the list it is in here without the authority of those phases on its own object (names rule N1a)
	}
	DMibActorPhase(Destroy) void f_ChainInPhase()
	{
		mp_Held.f_InsertLast(mp_Chain.f_GetFirst()); // C: the authority of the phases
	}
	// An owning list that transfers nodes between lists of its own kind: the entry leaves mp_Nodes when it is linked into
	// another such list, whatever that is declared (a declaration that the other holds mp_Nodes's entries is itself refused:
	// it holds elements by value). An owning collection linked into a list of ANOTHER kind keeps the entry (above).
	void f_Transfer()
	{
		mp_Nodes.f_InsertAfter(mp_Nodes.f_GetFirst(), mp_Nodes.f_GetFirst()); // C: within the same list
		mp_NodesOther.f_InsertAfter(mp_Nodes.f_GetFirst(), mp_NodesOther.f_GetFirst()); // W: a node moved out of mp_Nodes
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Nodes' is declared to lose entries only in Destroy, but it loses an entry to 'f_InsertAfter', which unlinks it from the list it is in here without the authority of those phases on its own object (names rule N1a)
		mp_NodesHeld.f_InsertAfter(mp_Nodes.f_GetFirst(), mp_NodesHeld.f_GetFirst()); // W: still a removal from mp_Nodes
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Nodes' is declared to lose entries only in Destroy, but it loses an entry to 'f_InsertAfter', which unlinks it from the list it is in here without the authority of those phases on its own object (names rule N1a)
	}
	DMibActorPhase(Destroy) void f_TransferInPhase()
	{
		mp_NodesOther.f_InsertAfter(mp_Nodes.f_GetFirst(), mp_NodesOther.f_GetFirst()); // C: the authority of the phases
		mp_NodesHeld.f_InsertAfter(mp_Nodes.f_GetFirst(), mp_NodesHeld.f_GetFirst()); // C
	}
	// An entry of an owning collection linked into a local list: a local holder of it isn't declared at all; reported as before.
	void f_LocalList()
	{
		NA83::TCPlainLinkList<CEntry, __builtin_offsetof(CEntry, m_FreeLink)> Local;
		Local.f_InsertLast(fp_FirstFree()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses an entry to 'f_InsertLast', which unlinks it from the list it is in here without the authority of those phases on its own object (names rule N1a)
	}
};
