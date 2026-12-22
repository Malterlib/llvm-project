// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Owner (N5): the key made fresh for a collection and the entry added by it, then removed by it, where the collection is
// reached through a local pointer that the loop steps to the next node: what counts is the way from the addition to the
// removal (the last time the addition ran), not the way round the loop's back edge, which runs the addition again. A step of
// the pointer between the addition and the removal, and a removal by another key, break the proof. W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CKeyed = NMib::NContainer::TCMap<int, int>;
// (A fresh key of a number: a scalar the loop's body makes each turn.)
int fg_RandomID(CKeyed &_Container);
struct CHolder
{
	DMibActorEntries(Destroy, Owner) CKeyed m_Owned;
};
struct CNode
{
	CNode *m_pNext = nullptr;
	CHolder m_Holder;
	DMibActorEntries(Destroy, Owner) CKeyed m_Direct;
};
struct CApp : CPhaseActor
{
	CNode *mp_pHead = nullptr;
	void f_For()
	{
		for (CNode *pNode = mp_pHead; pNode; pNode = pNode->m_pNext)
		{
			auto Key = fg_RandomID(pNode->m_Direct);
			pNode->m_Direct[Key];
			pNode->m_Direct.f_Remove(Key); // C
		}
	}
	void f_ForHolder()
	{
		for (CNode *pNode = mp_pHead; pNode; pNode = pNode->m_pNext)
		{
			auto Key = fg_RandomID(pNode->m_Holder.m_Owned);
			pNode->m_Holder.m_Owned[Key];
			pNode->m_Holder.m_Owned.f_Remove(Key); // C
		}
	}
	void f_While(CNode *_pNode)
	{
		while (_pNode)
		{
			auto Key = fg_RandomID(_pNode->m_Direct);
			_pNode->m_Direct[Key];
			_pNode->m_Direct.f_Remove(Key); // C
			_pNode = _pNode->m_pNext;
		}
	}
	void f_StepBetween()
	{
		for (CNode *pNode = mp_pHead; pNode; pNode = pNode->m_pNext)
		{
			auto Key = fg_RandomID(pNode->m_Direct);
			pNode->m_Direct[Key];
			pNode = pNode->m_pNext;
			pNode->m_Direct.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Direct' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Direct); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		}
	}
	void f_OtherKey(CNode *_pOther)
	{
		for (CNode *pNode = mp_pHead; pNode; pNode = pNode->m_pNext)
		{
			auto Key = fg_RandomID(pNode->m_Direct);
			pNode->m_Direct[Key];
			_pOther->m_Direct.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Direct' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Direct); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		}
	}
};
