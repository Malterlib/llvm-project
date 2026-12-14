// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 65 item 3: the first review's section B with the phase rows, each item at its general fact or shown
// sound. B1: an actor is a class derived from the framework's NMib::NConcurrency::CActor, by its qualified name (the
// walk's shared definition; Assignment 66 item 4: a class named CActor in another namespace is no actor). B2: memset by the conversion of the address to `void *`, a
// destroying template by generic code. B5: a closure that leaves keeps what its captures hold. B6: what a call joins
// into the object (a bodiless accessor's result) is not the own object. B9: a handle in a capture of a closure whose
// body is a root of its own is given to it where the closure is called. W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
namespace std
{
	void *memset(void *_pDest, int _Value, decltype(sizeof(0)) _Size);
	template <class t_CType>
	void destroy(t_CType *_pFirst, t_CType *_pLast) { for (; _pFirst != _pLast; ++_pFirst) _pFirst->~t_CType(); }
}
namespace NMine
{
	struct CActor {};
}
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
// B1: a class derived from a class named CActor in another namespace is no actor (Assignment 66 item 4).
struct CNotActor : NMine::CActor { DMibActorEntries(Destroy) CMap m_Items; };
template <typename t_CValue>
void fg_Assign(t_CValue &_Value) { _Value = t_CValue{}; }
struct CApp : CPhaseActor
{
	CState mp_State;
	CNotActor mp_NotActor;
	NMib::NStorage::TCSharedPointer<CNotActor> mp_pNotActor;
	TCFunction<void ()> mp_fLater;
	DMibActorEntries(Destroy) CMap mp_Items;
	CApp *mp_pOther = nullptr;
	CState &fp_OtherState();
	void f_B1a() { mp_pNotActor = nullptr; } // W: B1, a holder: its owner reset ends it
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
	void f_B1b() { fg_Assign(mp_NotActor); } // W: B1, a holder given to generic code: a change at the call
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	// B2: by the conversion to void *, and as generic code.
	void f_B2a() { std::memset(&mp_State, 0, sizeof(mp_State)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_Items' has its address converted here to 'void *', throug{{.*}}
	void f_B2b() { std::destroy(&mp_State, &mp_State + 1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	// B5: a closure that leaves, its capture of a view: judged in its body.
	void f_B5a() { mp_fLater = [&Items = mp_Items] { Items.f_Clear(); }; } // W
// (Assignment 79: an init-capture by reference designates what it is bound to, followed into the body; the capture at :39 before.)
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
	void f_B5b() { mp_fLater = [pItems = &mp_Items] { (void)pItems; }; } // C: kept in a closure that leaves, followed into its body, which does nothing with it (Assignment 77, F1b; W before)
	void f_B5c() { mp_fLater = [pItems = &mp_Items] { pItems->f_Clear(); }; } // W: in the closure's body
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
	// B6: a bodiless accessor's result, another actor's state.
	DMibActorPhase(Destroy) void f_B6() { fp_OtherState().m_Items.f_Clear(); } // W: it may be another actor's
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
	// B9: a handle in a closure's capture.
	void f_B9a() { auto It = mp_Items.f_GetIterator(); auto fRemove = [It]() mutable { It.f_Remove(); }; fRemove(); } // W
// (Assignment 79, captured classes: the iterator's copy is followed into the closure's body, its removal reported there; the
// call at :103 before.)
// CHECK-MESSAGES: :[[@LINE-3]]:85: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
	void f_B9b() { auto It = mp_Items.f_GetIterator(); mp_fLater = [It]() mutable { It.f_Remove(); }; } // W
// (Assignment 79, captured classes: followed into the body; the capture at :66 before.)
// CHECK-MESSAGES: :[[@LINE-2]]:82: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
};
