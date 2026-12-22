// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter,malterlib-coroutine-reference-capture,malterlib-coroutine-unsafe-this,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// A function that isn't listed MAY give back what it is given, by its type. That is only added to what else is known of the call:
// that it clears the owner stays, as for its twin that gives nothing. Marks: // W wrong, // C correct, a line without one as it is reported.
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency; TCFuture<int> fg_Work();
struct CState; TCSharedPointer<CState> &fg_Clear(TCSharedPointer<CState> &_p); void fg_ClearV(TCSharedPointer<CState> &_p); TCSharedPointer<CState> &&fg_Pick(TCSharedPointer<CState> &_p); namespace NOwn { TCSharedPointer<CState> &&fg_Move(TCSharedPointer<CState> &_p); }
struct CState { int m_Value = 0;
	TCFuture<int> a01() { TCSharedPointer<CState> pThis = fg_Explicit(this); return fg_CallSafe([this, pThis]() -> TCFuture<int> { co_await fg_Work(); co_return m_Value; }); } // C
	TCFuture<int> a02() { TCSharedPointer<CState> pThis = fg_Explicit(this); fg_ClearV(pThis); return fg_CallSafe([this, pThis]() -> TCFuture<int> { co_await fg_Work(); co_return m_Value; }); } 
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: a TCFuture coroutine lambda captures 'this' of 'CState', which is not an actor, so th{{.*}}
	TCFuture<int> a03() { TCSharedPointer<CState> pThis = fg_Explicit(this); fg_Clear(pThis); return fg_CallSafe([this, pThis]() -> TCFuture<int> { co_await fg_Work(); co_return m_Value; }); } 
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: a TCFuture coroutine lambda captures 'this' of 'CState', which is not an actor, so th{{.*}}
	TCFuture<int> a04() { TCSharedPointer<CState> pThis = fg_Explicit(this); return fg_CallSafe([this, pKeep = fg_Pick(pThis)]() -> TCFuture<int> { co_await fg_Work(); co_return m_Value; }); } 
	TCFuture<int> a05() { TCSharedPointer<CState> pThis = fg_Explicit(this); return fg_CallSafe([this, pKeep = NOwn::fg_Move(pThis)]() -> TCFuture<int> { co_await fg_Work(); co_return m_Value; }); } 
	TCFuture<int> a06() { TCSharedPointer<CState> pThis = fg_Explicit(this); return fg_CallSafe([this, pKeep = fg_Move(pThis)]() -> TCFuture<int> { co_await fg_Work(); co_return m_Value; }); } // C
	TCFuture<int> a07() { return fg_CallSafe([this]() -> TCFuture<int> { co_await fg_Work(); co_return m_Value; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a TCFuture coroutine lambda captures 'this' of 'CState', which is not an actor, so th{{.*}}
	TCFuture<int> a08() { TCSharedPointer<CState> pThis = fg_Explicit(this); pThis = nullptr; return fg_CallSafe([this, pThis]() -> TCFuture<int> { co_await fg_Work(); co_return m_Value; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: a TCFuture coroutine lambda captures 'this' of 'CState', which is not an actor, so th{{.*}}
};
