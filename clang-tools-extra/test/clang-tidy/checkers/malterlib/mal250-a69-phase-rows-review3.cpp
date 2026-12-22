// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// Assignment 69 (the phase rows; the third code review's findings, each at its general fact). W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CState
{
	DMibActorEntries(Destroy) CMap m_Items;
};

// A4: generic code given the whole actor is exempt only for what it does to the whole object; a use of one of the
// actor's annotated members is judged in the body like in any function.
namespace NA4
{
	template <typename t_CApp> void fg_ClearItems(t_CApp &_App) { _App.mp_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	template <typename t_CApp> void fg_FindItems(t_CApp &_App) { (void)_App.mp_Items.f_FindEqual(1); } // C
	template <typename t_CApp> void fg_Destroy(t_CApp *_pApp) { _pApp->~t_CApp(); } // W (the whole actor: the stated limit) [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'mp_Items' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own object (names rule N2)
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		void f_G1() { fg_ClearItems(*this); } // C here (reported in the body)
		void f_G2() { fg_FindItems(*this); } // C
		void f_G3() { fg_Destroy(this); } // C (the stated limit)
	};
}

// A1: a loop's recurrence (`p = p->m_pNext`) is one summary place for every node of the chain, not a chain past the
// path limit: the members the rows follow stay named under it. A root that only reads what a cut reaches is analysed.
namespace NA1
{
	struct CNode
	{
		CNode *m_pNext = nullptr;
		CState m_State;
	};
	struct CApp : CPhaseActor
	{
		CNode *mp_pHead = nullptr;
		int f_R1() { int n = 0; for (CNode *p = mp_pHead; p; p = p->m_pNext) n += p->m_State.m_Items.f_FindEqual(1) ? 1 : 0; return n; } // C
		void f_R2() { for (CNode *p = mp_pHead; p; p = p->m_pNext) p->m_State.m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_R3() { for (CNode *p = mp_pHead; p; p = p->m_pNext) p->m_State.m_Items.f_Clear(); } // W (another object's)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		bool f_R4(int _Key) { CNode *p = mp_pHead; while (p && !p->m_State.m_Items.f_FindEqual(_Key)) p = p->m_pNext; return p != nullptr; } // C
		int f_R5() { int n = 0; for (CNode *p = mp_pHead; p; p = p->m_pNext->m_pNext) ++n; return n; } // C
		void f_R6() { mp_pHead->m_pNext->m_pNext->m_State.m_Items.f_Clear(); } // W (the chain written)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	};
}

// A2 / C2: an element of a container whose elements hold collections the rows follow is a holder wherever holders are
// judged: given to generic code, its address kept. An entry of a collection the rows follow is not (the stated limit).
namespace NA2
{
	template <typename t_CValue> void fg_Reset(t_CValue &_Value) { _Value = t_CValue{}; } // W (judged at the callers) [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	template <typename t_CValue> void fg_ResetPtr(t_CValue *_pValue) { *_pValue = t_CValue{}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	CState *g_pKept = nullptr;
	struct CApp : CPhaseActor
	{
		TCMap<int, CState> mp_Map;
		TCVector<CState> mp_Vec;
		DMibActorEntries(Destroy) TCMap<int, CState> mp_States;
		void f_E1() { fg_Reset(mp_Map[1]); } // C [switch R1: a holder handed on keeps its annotation]
		void f_E2() { fg_ResetPtr(mp_Map.f_FindEqual(1)); } // C [switch R1: a holder handed on keeps its annotation]
		void f_E3() { fg_Reset(mp_Vec[0]); } // C [switch R1: a holder handed on keeps its annotation]
		void f_E4() { auto &rState = mp_Map[1]; fg_Reset(rState); } // C [switch R1: a holder handed on keeps its annotation]
		DMibActorPhase(Destroy) void f_E5() { fg_Reset(mp_Map[1]); } // C (the own object's, in the phase)
		void f_E6() { (void)mp_Map[1].m_Items.f_FindEqual(1); } // C
		void f_K1() { g_pKept = &mp_Map[1]; } // C [switch R1: a holder handed on keeps its annotation]
		void f_K2() { g_pKept = mp_Map.f_FindEqual(1); } // C [switch R1: a holder handed on keeps its annotation]
		void f_K3() { g_pKept = &mp_States[1]; } // C (an entry of a followed collection: the stated limit)
	};
}

// A3: an owner's accesses are named (operator*, operator-> and OwnerAccessMethods), never inferred from a declaration:
// another const accessor, without a body, may give another object.
namespace NA69
{
	template <typename t_CValue>
	struct TCOwner
	{
		t_CValue *operator -> () const;
		t_CValue &operator * () const;
		t_CValue *f_Get() const;
		t_CValue *f_GetFallback() const;
	};
}
namespace NA3
{
	struct COwned
	{
		DMibActorEntries(Destroy, Owner) TCMap<CStr, int> m_Owned;
	};
	struct CApp : CPhaseActor
	{
		NA69::TCOwner<COwned> mp_pState;
		DMibActorPhase(Destroy) void f_O1() { mp_pState.f_GetFallback()->m_Owned.f_Clear(); } // W (not what it owns)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_O2() { mp_pState->m_Owned.f_Clear(); } // C
		DMibActorPhase(Destroy) void f_O3() { mp_pState.f_Get()->m_Owned.f_Clear(); } // C (OwnerAccessMethods)
		void f_O4() { auto K = fg_RandomID(mp_pState->m_Owned); mp_pState->m_Owned[K]; mp_pState.f_GetFallback()->m_Owned.f_Remove(K); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_O5() { auto K = fg_RandomID(mp_pState->m_Owned); (*mp_pState).m_Owned[K]; mp_pState.f_Get()->m_Owned.f_Remove(K); } // C
	};
}

// B' (a): what a member function's body stores into its object (also through a function it calls) is that object's
// content at the call. Of a constructor, the same summary is applied to the object it makes, but a frame object of a
// class that isn't a cell kind keeps nothing the solver remembers: STOPPED (Assignment 69), its line unreported.
namespace NBa
{
	using CMap = TCMap<int, int>;
	struct CApp;
	struct CRef
	{
		CMap const *m_p = nullptr;
		void f_Set(CApp const &_App);
	};
	struct CMade
	{
		CMap const *m_p;
		CMade(CApp const &_App);
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		void f_S1() { CRef Ref; Ref.f_Set(*this); const_cast<CMap *>(Ref.m_p)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		void f_S2() { CRef Ref; Ref.f_Set(*this); (void)Ref.m_p->f_FindEqual(1); } // C
		void f_S3() { CMade Made(*this); const_cast<CMap *>(Made.m_p)->f_Clear(); } // W (the constructor's stores remembered: Assignment 70)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	};
	inline void CRef::f_Set(CApp const &_App) { m_p = &_App.mp_Items; }
	inline CMade::CMade(CApp const &_App) : m_p(&_App.mp_Items) {}
}

// B' (b): an entry of the entry lists names every overload unless an arity is given; a const member function never
// adds (a const operator[] is a lookup).
namespace NA69B
{
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		t_CValue &operator [] (t_CKey const &_Key);
		t_CValue const *operator [] (t_CKey const &_Key) const;
		t_CValue &f_TryEmplace(t_CKey const &_Key);
		t_CValue &f_TryEmplace(void const *_pHint, t_CKey const &_Key);
		bool f_Remove(t_CKey const &_Key);
	};
}
namespace NBb
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy, Owner) NA69B::TCMap<CStr, int> mp_Owned;
		void f_L1() { auto K = fg_RandomID(mp_Owned); auto const &rOwned = mp_Owned; (void)rOwned[K]; mp_Owned.f_Remove(K); } // W (never added)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_L2() { auto K = fg_RandomID(mp_Owned); mp_Owned.f_TryEmplace(nullptr, K); mp_Owned.f_Remove(K); } // C (the key second)
		void f_L3() { auto K = fg_RandomID(mp_Owned); mp_Owned.f_TryEmplace(K); mp_Owned.f_Remove(K); } // C
		void f_L4() { auto K = fg_RandomID(mp_Owned); mp_Owned[K]; mp_Owned.f_Remove(K); } // C
	};
}

// B' (c), (d): the fresh-key identity through a pointer member ends where the unit takes the member's address by any
// use but a load, a store or a member call in place (a structured binding, a pointer to the member formed), and where
// the member is written through another way to its object (a pointer to it, a base class pointer, a helper whose body
// writes it).
namespace NBc
{
	using CMap = TCMap<CStr, int>;
	struct COwnedState
	{
		DMibActorEntries(Destroy, Owner) CMap m_Owned;
	};
	struct CCursor
	{
		COwnedState *m_pCur = nullptr;
	};
	struct CCursor2
	{
		COwnedState *m_pCur = nullptr;
	};
	struct CApp : CPhaseActor
	{
		CCursor mp_Cursor;
		CCursor2 mp_Cursor2;
		COwnedState *mp_pOther = nullptr;
		COwnedState **mp_ppKept = nullptr;
		COwnedState *CCursor2::*mp_pmCur = &CCursor2::m_pCur;
		void f_T1() { auto &[rCur] = mp_Cursor; mp_ppKept = &rCur; } // C
		void f_W1() { auto K = fg_RandomID(mp_Cursor.m_pCur->m_Owned); mp_Cursor.m_pCur->m_Owned[K]; *mp_ppKept = mp_pOther; mp_Cursor.m_pCur->m_Owned.f_Remove(K); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_W2() { auto K = fg_RandomID(mp_Cursor2.m_pCur->m_Owned); mp_Cursor2.m_pCur->m_Owned[K]; *mp_ppKept = mp_pOther; mp_Cursor2.m_pCur->m_Owned.f_Remove(K); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_W3() { auto K = fg_RandomID(mp_Cursor.m_pCur->m_Owned); mp_Cursor.m_pCur->m_Owned[K]; mp_Cursor.m_pCur->m_Owned.f_Remove(K); } // C
	};
}
namespace NBd
{
	using CMap = TCMap<CStr, int>;
	struct COwnedState
	{
		DMibActorEntries(Destroy, Owner) CMap m_Owned;
	};
	struct CApp;
	struct CHelper
	{
		CApp *m_pApp = nullptr;
		void f_Advance();
		void f_Nothing() {}
	};
	struct CBase
	{
		COwnedState *mp_pCur = nullptr;
	};
	struct CApp : CPhaseActor, CBase
	{
		COwnedState *mp_pOther = nullptr;
		CApp *mp_pSelf = this;
		CHelper mp_Helper{this};
		CBase *mp_pBase = this;
		void f_A1() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; mp_pSelf->mp_pCur = mp_pOther; mp_pCur->m_Owned.f_Remove(K); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_A2() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; mp_Helper.f_Advance(); mp_pCur->m_Owned.f_Remove(K); } // W [impl85 R3 section 5, the coordinator's Q-A: a call given an object whose declared type reaches what holds the variables the collection is reached through disturbs (CHelper holds CApp *)]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_A3() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; mp_pBase->mp_pCur = mp_pOther; mp_pCur->m_Owned.f_Remove(K); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_A4() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; mp_Helper.f_Nothing(); mp_pCur->m_Owned.f_Remove(K); } // W [impl85 R3 section 5, the coordinator's Q-A: a call given an object whose declared type reaches what holds the variables the collection is reached through disturbs (CHelper holds CApp *); f_Nothing's declaration is f_Advance's; C before]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_A5() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; mp_pCur->m_Owned.f_Remove(K); } // C
	};
	inline void CHelper::f_Advance() { m_pApp->mp_pCur = m_pApp->mp_pOther; }
}

// Item 1 (the family's new kinds): an Objective-C block's `this` is the own object of the member function it is
// written in (its body verified as that function's); a pointer to a holder bound to a forwarding `T &&` of generic code
// is a view of the holder given to it (depth 1, past the move of the pointer itself).
namespace NF
{
	template <typename t_CType> void fg_KeepForward(t_CType &&_Value);
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		CState mp_State;
		DMibActorPhase(Destroy) void f_B1() { ^{ mp_Items.f_Clear(); }(); } // C
		void f_B2() { ^{ mp_Items.f_Clear(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_K1() { fg_KeepForward(&mp_State); } // C [switch R1: a holder handed on keeps its annotation]
		DMibActorPhase(Destroy) void f_K2() { fg_KeepForward(&mp_State); } // C
	};
}
