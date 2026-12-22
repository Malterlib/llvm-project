// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Owner (names rule N5) between the fresh key and the removal, by declarations only (the coordinator's Q-A of
// 2026-12-19): the key the entry is added by must be the one made fresh for that collection (nothing between the fresh
// key and the addition may change the key or how the collection is reached), and a call given an object CHANGEABLY (a
// non-const member function called on it, given by non-const reference or pointer or by value, a closure called, its
// destructor that isn't trivial) disturbs a variable the collection is reached through, or an escaped key, when the
// object's declared type reaches what holds it through pointer or reference members. What answers a false report: a
// const member function, an object given by reference or pointer to const. W reported, C clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<NMib::NStr::CStr, int>;
struct COwned { DMibActorEntries(Destroy, Owner) CMap m_Owned; };
struct CApp;
struct CHelper
{
	CApp *m_pApp = nullptr;
	void f_Step();
	void f_Look() const;
};
struct CPlain
{
	int m_Count = 0;
	NMib::NStr::CStr m_Name;
	void f_Step();
};
void fg_Modify(NMib::NStr::CStr &_Key);
void fg_Look(CHelper const &_Helper);
void fg_Step(CHelper &_Helper);
struct CApp : CActor
{
	DMibActorEntries(Destroy, Owner) CMap mp_Owned;
	COwned *mp_pCur = nullptr;
	COwned *mp_pOther = nullptr;
	CHelper mp_Helper;
	CPlain mp_Plain;

	// The key changed between its making and the addition.
	void f_KeyChangedBefore() { auto Key = fg_RandomID(mp_Owned); fg_Modify(Key); mp_Owned[Key]; mp_Owned.f_Remove(Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	// Made fresh for one collection, added to another.
	void f_RepointedBefore() { auto Key = fg_RandomID(mp_pCur->m_Owned); mp_pCur = mp_pOther; mp_pCur->m_Owned[Key]; mp_pCur->m_Owned.f_Remove(Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	// A helper whose declared type reaches the actor, changeably.
	void f_HelperStep() { auto Key = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[Key]; fg_Step(mp_Helper); mp_pCur->m_Owned.f_Remove(Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	// The answers by declaration: a const member function, a reference to const.
	void f_HelperLook() { auto Key = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[Key]; mp_Helper.f_Look(); mp_pCur->m_Owned.f_Remove(Key); } // C
	void f_HelperGivenConst() { auto Key = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[Key]; fg_Look(mp_Helper); mp_pCur->m_Owned.f_Remove(Key); } // C
	// What reaches no class that holds the variables: no disturbance.
	void f_PlainStep() { auto Key = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[Key]; mp_Plain.f_Step(); mp_pCur->m_Owned.f_Remove(Key); } // C
	// The collection's own functions between, another addition by the key among them: on the collection only.
	void f_AddedTwice() { auto Key = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[Key]; mp_pCur->m_Owned[Key]; mp_pCur->m_Owned.f_Remove(Key); } // C
	// A collection named on this directly: nothing it is reached through can change.
	void f_DirectHelperStep() { auto Key = fg_RandomID(mp_Owned); mp_Owned[Key]; mp_Helper.f_Step(); mp_Owned.f_Remove(Key); } // C
};
