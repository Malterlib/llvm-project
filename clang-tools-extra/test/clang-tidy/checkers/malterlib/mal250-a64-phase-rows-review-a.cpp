// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The phase rows on the first code review's defects (Assignment 64,
// reviews/code-review-phase-rows-1 A2, A4, A7, C1): `// W` must warn, `// C`
// must stay clean, each by the definition and the coordinator's decisions.

#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;

// A4: the list judgement follows the object, not the type written at the
// call (a listed container's base, unlisted, named by a reference, a pointer
// or a cast).
namespace NMine
{
	template <typename t_CKey>
	struct TCSetBase
	{
		bool f_Remove(t_CKey const &_Key);
		void f_Clear();
	};
	template <typename t_CKey>
	struct TCSet : TCSetBase<t_CKey>
	{
		t_CKey *f_FindEqual(t_CKey const &_Key);
	};
}
struct CBases : CPhaseActor
{
	DMibActorEntries(Destroy) NMine::TCSet<int> mp_Set;
	void f_Reference() { NMine::TCSetBase<int> &rBase = mp_Set; rBase.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'mp_Set' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_Pointer() { NMine::TCSetBase<int> *pBase = &mp_Set; pBase->f_Remove(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_Set' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	void f_Cast() { static_cast<NMine::TCSetBase<int> &>(mp_Set).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Set' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void f_InPhase() { NMine::TCSetBase<int> &rBase = mp_Set; rBase.f_Clear(); } // C
};

// A2 (the coordinator's decision replacing Assignment 61's (iv)): a handle
// given to a function is a hand-out whatever the parameter's constness; a
// local object made from it carries it.
using CMap = TCMap<int, int>;
CMap::CIterator g_It;
void fg_KeepBody(CMap::CIterator const &_It) { g_It = _It; }
void fg_KeepNoBody(CMap::CIterator const &_It);
struct CItHolderBase : CMap::CIterator
{
	CItHolderBase(CMap::CIterator const &_It) : CMap::CIterator(_It) {}
};
struct CHandles : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	void f_Body() { auto It = mp_Items.f_GetIterator(); fg_KeepBody(It); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_NoBody() { auto It = mp_Items.f_GetIterator(); fg_KeepNoBody(It); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_Local() { auto It = mp_Items.f_GetIterator(); CItHolderBase Kept(It); Kept.f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_LocalOnly() { auto It = mp_Items.f_GetIterator(); CItHolderBase Kept(It); (void)Kept; } // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
};

// A7: the fresh key's collection is the same object only while nothing
// writes what it is reached through; a key kept in a local struct.
using CKeyMap = TCMap<CStr, int>;
struct CKeyBox
{
	CStr m_Key;
};
struct CState
{
	DMibActorEntries(Destroy, Owner) CKeyMap m_Owned;
};
struct CFresh : CPhaseActor
{
	DMibActorEntries(Destroy, Owner) CKeyMap mp_Owned;
	CState *mp_pCur = nullptr;
	CState *mp_pOther = nullptr;
	void fp_Advance();
	void f_Called() { auto Key = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[Key]; fp_Advance(); mp_pCur->m_Owned.f_Remove(Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	void f_Stored() { auto Key = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[Key]; mp_pCur = mp_pOther; mp_pCur->m_Owned.f_Remove(Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	void f_Unchanged() { auto Key = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[Key]; mp_pCur->m_Owned.f_Remove(Key); } // C
	void f_InStruct() { CKeyBox Box; Box.m_Key = fg_RandomID(mp_Owned); mp_Owned[Box.m_Key]; mp_Owned.f_Remove(Box.m_Key); } // C
};

// C1 (decided): a referring member keeps a collection only of its own object.
struct CReferring : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	DMibActorEntries(Destroy) CMap *mp_pR = nullptr;
	CReferring *mp_pOther = nullptr;
	void f_Own() { mp_pR = &mp_Items; } // C
	void f_Other() { mp_pR = &mp_pOther->mp_Items; } // C [switch R1: a holder handed on keeps its annotation]
	void f_IntoOther() { mp_pOther->mp_pR = &mp_Items; } // C [switch R1: a holder handed on keeps its annotation]
};
