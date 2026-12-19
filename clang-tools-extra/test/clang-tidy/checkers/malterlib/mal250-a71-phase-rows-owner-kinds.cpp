// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 71 (the phase rows; the fourth review's A1 and A2): what a local owner refers to follows the owner's
// value, by its kind (OwnerTypes): a copy of a shared or weak one, or of one of the `pointer` kind, refers to what
// its source refers to; a `pointer`-kind owner's accesses give the object it refers to. W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
// (The lit options' OwnerTypes by name: TCAutoClearPtr=pointer, TCWeakPointer=weak, TCUniquePointer=unique.)
namespace NA71
{
template <typename t_CType>
struct TCAutoClearPtr
{
	t_CType *m_pObject = nullptr;
	t_CType *operator -> () const;
	t_CType &operator * () const;
	TCAutoClearPtr &operator = (t_CType *_pObject);
};
template <typename t_CType>
struct TCWeakPointer
{
	NMib::NStorage::TCSharedPointer<t_CType> f_Lock() const;
};
template <typename t_CType>
struct TCUniquePointer
{
	TCUniquePointer();
	TCUniquePointer(TCUniquePointer &&_Other);
	t_CType *operator -> () const;
	t_CType &operator * () const;
};
}
template <typename t_CValue>
void fg_Reset(t_CValue &_Value) { _Value = t_CValue{}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
struct CApp : CPhaseActor
{
	NMib::NStorage::TCSharedPointer<CState> mp_pState;
	NA71::TCWeakPointer<CState> mp_pWeak;
	NA71::TCAutoClearPtr<CState> mp_pAuto;
	NA71::TCUniquePointer<CState> mp_pUnique;
	// A1: a local copy of a shared owner refers to the actor's own state.
	void f_S1() { auto pLocal = mp_pState; pLocal->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_S2() { auto pLocal = mp_pState; *pLocal = {}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	void f_S4() { auto pLocal = mp_pState; [&] { pLocal->m_Items.f_Clear(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_S5() { NMib::NStorage::TCSharedPointer<CState> pLocal(new CState); pLocal->m_Items.f_Clear(); } // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_S6() { NMib::NStorage::TCSharedPointer<CState> pLocal; pLocal = mp_pState; pLocal->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
// CHECK-MESSAGES: :[[@LINE-2]]:84: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void f_S7() { auto pLocal = mp_pState; pLocal->m_Items.f_Clear(); } // W (the own state, in its phase) [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_S8() { auto pLocal = mp_pState; auto pOther = pLocal; pOther->m_Items.f_Clear(); } // W (a copy of a copy)
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	// A weak owner locked: the object it refers to (not the actor's own).
	void f_W1() { auto pLocal = mp_pWeak.f_Lock(); pLocal->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void f_W2() { auto pLocal = mp_pWeak.f_Lock(); pLocal->m_Items.f_Clear(); } // W (another object)
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	// A unique owner moved into a local: the move-out is the holder's sink; what the local owns is its own.
	void f_U1() { auto pLocal = fg_Move(mp_pUnique); pLocal->m_Items.f_Clear(); } // C (the move-out on this line)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out with its owner here without the authority of those phases on its own object (names rule N2)
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	// A2: a `pointer`-kind owner's accesses give the object it refers to; a copy refers to the same.
	void f_P1() { fg_Reset(*mp_pAuto); } // C (generic code given a view of a holder) [switch R1: a holder handed on keeps its annotation]
	DMibActorPhase(Destroy) void f_P2() { fg_Reset(*mp_pAuto); } // C (another object's) [switch R1: a holder handed on keeps its annotation]
	void f_P3() { auto pLocal = mp_pAuto; pLocal->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void f_P4() { mp_pAuto->m_Items.f_Clear(); } // W (another object's)
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};
