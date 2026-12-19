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

	void f_Link()
	{
		mp_Free.f_InsertLast(fp_FirstFree()); // C
		mp_Free.f_InsertLast(mp_pLast); // C
		mp_Free.f_InsertLast(&mp_Pool.f_InsertLast()); // C
		mp_Plain.f_InsertLast(fp_FirstFree()); // W [impl82 R3 (b)2]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses an entry to 'f_InsertLast', which unlinks it from the list it is in here without the authority of those phases on its own object (names rule N1a)
		mp_Plain.f_InsertLast(mp_pLast); // W: the member is declared an entry of mp_Pool [impl82 R3 (b)2; C before]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses an entry to 'f_InsertLast', which unlinks it from the list it is in here without the authority of those phases on its own object (names rule N1a)
	}
	DMibActorPhase(Destroy) void f_LinkInPhase()
	{
		mp_Plain.f_InsertLast(fp_FirstFree()); // C
		mp_Plain.f_InsertLast(&mp_Pool.f_InsertLast()); // C
	}
};
