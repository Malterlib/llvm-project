// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 68 item 3 (the phase rows; the second review's A7): the fresh-key credit's identity of a collection reached
// through a pointer member holds only while nothing may have written that pointer. Where the unit takes the member's
// address other than for a direct load or store (here a default member initializer, `CState **mp_ppCur = &mp_pCur;`),
// a store of its type through what no place excludes, a non-const call on an object that can hold its address and a
// call given what can hold it end the identity. A member whose address the unit never takes keeps it across them.
// W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<NMib::NStr::CStr, int>;
struct CState { DMibActorEntries(Destroy, Owner) CMap m_Owned; };
struct CHelper { CState **m_ppCur = nullptr; void f_Repoint(CState *_pTo) { *m_ppCur = _pTo; } void f_Read() const {} }; // C (a holder's address, a pointer parameter's, kept in memory: A2) [switch R1: a holder handed on keeps its annotation]
void fg_Bodiless(CState **_ppCur);
void fg_Other(int *_pValue);
struct CApp : CPhaseActor
{
	CState *mp_pCur = nullptr;
	CState *mp_pOther = nullptr;
	CHelper mp_Helper;
	CState **mp_ppCur = &mp_pCur;
	int *mp_pInt = nullptr;
	// The pointer member re-pointed through what holds its address: W.
	void f_A1() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; *mp_ppCur = mp_pOther; mp_pCur->m_Owned.f_Remove(K); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	void f_A4() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; mp_Helper.f_Repoint(mp_pOther); mp_pCur->m_Owned.f_Remove(K); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	void f_A7() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; fg_Bodiless(mp_ppCur); mp_pCur->m_Owned.f_Remove(K); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	// Nothing in between that can write it: C.
	void f_A6() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; mp_pCur->m_Owned.f_Remove(K); } // C
	void f_A8() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; mp_Helper.f_Read(); mp_pCur->m_Owned.f_Remove(K); } // C (a const call)
	void f_A9() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; *mp_pInt = 1; fg_Other(mp_pInt); mp_pCur->m_Owned.f_Remove(K); } // W (another type) [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
};
// The same member, its address never taken in the unit: the identity holds across the same code.
struct CPlain : CPhaseActor
{
	CState *mp_pCur = nullptr;
	CState *mp_pOther = nullptr;
	CHelper mp_Helper;
	CState **mp_ppOther = &mp_pOther;
	void f_B1() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; *mp_ppOther = mp_pCur; mp_Helper.f_Repoint(mp_pOther); mp_pCur->m_Owned.f_Remove(K); } // W [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
};
