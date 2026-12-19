// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --implicit-check-not='warning:' %s

// The local rule: the function's own storage and Owner's proof within one body. An object a call gives by value is the
// function's own temporary; an owner parameter by value is the function's own, with what it owns (also in a coroutine,
// whose frame's copy is made from it). Owner: the fresh key in a member of the function's own local struct, assigned
// there; the collection reached through an owner member's accesses (`->`, `*`, `f_Get()`) or by a constant subscript
// of a container; an addition by one of the lists' EntryAddingMethods. The result of a `co_await` of non-reference type
// is the coroutine's own value (D14); of reference type, any object. A function declared to give back its argument
// (`DMibForwardsArgument`, the coroutine context's `await_transform`) gives what the argument designates (D15): the
// awaitable `operator co_await() &&` moves from is the coroutine's own temporary when the operand is a prvalue, the own
// member when it is one (judged by authority), another object's when it is one. `// W` reported, `// C` clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<NMib::NStr::CStr, int>;

struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CKeyed { DMibActorEntries(Destroy, Owner) CMap m_Owned; };
struct CKeyBox { NMib::NStr::CStr m_Key; };
CState fg_MakeState();
void fg_TakeState(CState &&_State);

struct CStateAwaitable { bool await_ready(); void await_suspend(std::coroutine_handle<>); CState await_resume(); };
struct CStateRefAwaitable { bool await_ready(); void await_suspend(std::coroutine_handle<>); CState &await_resume(); };

TCFuture<NMib::NStorage::TCSharedPointer<CState>> fg_GetState();

struct CApp;
extern CApp *g_pOther;

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy, Owner) CMap mp_Owned;
	NMib::NStorage::TCSharedPointer<CKeyed> mp_pKeyed;
	TCFuture<CState> mp_Future;

	void f_ByValue() { fg_TakeState(fg_MakeState()); } // C: a call's result by value, the function's own temporary
	void f_OwnerParameter(NMib::NStorage::TCSharedPointer<CState> _pState) { auto pMoved = static_cast<NMib::NStorage::TCSharedPointer<CState> &&>(_pState); } // C
	void f_InStruct() { CKeyBox Box; Box.m_Key = NMib::NCryptography::fg_RandomID(mp_Owned); mp_Owned[Box.m_Key]; mp_Owned.f_Remove(Box.m_Key); } // C
	void f_ThroughOwner() { auto Key = NMib::NCryptography::fg_RandomID(mp_pKeyed->m_Owned); (*mp_pKeyed).m_Owned[Key]; mp_pKeyed.f_Get()->m_Owned.f_Remove(Key); } // C
	DMibActorPhase(Destroy) static void fs_Given(CApp *_pThis) { _pThis->mp_Owned.f_Clear(); } // C: a phase function's parameter (D6)
	DMibActorPhase(Destroy) static void fs_Reassigned(CApp *_pThis) { _pThis = g_pOther; _pThis->mp_Owned.f_Clear(); } // W: pointed elsewhere
	// CHECK: :[[@LINE-1]]:87: warning: 'mp_Owned' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without
	void f_OtherKey() { auto Key = NMib::NCryptography::fg_RandomID(mp_Owned); mp_Owned[Key]; CKeyBox Box; mp_Owned.f_Remove(Box.m_Key); } // W
	// CHECK: :[[@LINE-1]]:105: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven
	TCFuture<int> f_AwaitValue() { fg_TakeState(static_cast<CState &&>(co_await CStateAwaitable{})); co_return 0; } // C: D14
	TCFuture<int> f_AwaitIntoLocal() { auto State = co_await CStateAwaitable{}; fg_TakeState(static_cast<CState &&>(State)); co_return 0; } // C: D14
	TCFuture<int> f_AwaitReference() { fg_TakeState(static_cast<CState &&>(co_await CStateRefAwaitable{})); co_return 0; } // W: a reference result is any object
	// CHECK: :[[@LINE-1]]:50: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object
	TCFuture<int> f_AwaitPrvalue() { auto p = co_await fg_GetState(); co_return 0; } // C: D15, the coroutine's own temporary
	TCFuture<int> f_AwaitOwnMember() { auto State = co_await fg_Move(mp_Future); co_return 0; } // W: the own member moved out outside the phase
	// CHECK: :[[@LINE-1]]:50: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object
	DMibActorPhase(Destroy) TCFuture<int> fp_AwaitOwnMember() { auto State = co_await fg_Move(mp_Future); co_return 0; } // C: in its phase, on its own object
	DMibActorPhase(Destroy) TCFuture<int> fp_AwaitOther() { auto State = co_await fg_Move(g_pOther->mp_Future); co_return 0; } // W: another object's
	// CHECK: :[[@LINE-1]]:71: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object
};
