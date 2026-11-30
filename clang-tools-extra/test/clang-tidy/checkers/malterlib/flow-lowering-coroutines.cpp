// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope

// A coroutine's prologue and epilogue in the language's order, the body
// naming the parameters' copies, a final suspension after every co_return,
// the branches of a suspension and its edge to the destruction of what is
// alive there (LOWERING.md §5.1, §5.2).
#include "malterlib-concurrency.h"

using NMib::NConcurrency::TCFuture;
TCFuture<int> fg_Work();
struct CObject {
  CObject();
  CObject(CObject &&);
  ~CObject();
  int m_Value;
};
struct CChoosing {
  bool await_ready() const noexcept;
  bool await_suspend(std::coroutine_handle<>) const noexcept;
  int await_resume() const noexcept;
};
CChoosing fg_Choosing();

// The prologue in the language's order: the frame allocated, the parameter
// copied into it, the promise, get_return_object, the return to the caller,
// the initial suspension; the body names the copy; the co_return goes on to
// the final suspension; the frame's end: the promise, the copy, the
// deallocation.
TCFuture<int> fg_Copies(CObject Object, int &Reference) {
// CHECK-LABEL: root fg_Copies function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 coroutine-part in 0
// CHECK-NEXT: context 6 coroutine-part in 0
// CHECK-NEXT: context 7 root in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK-NEXT: context 10 coroutine-part in 0
// CHECK-NEXT: context 11 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(Object) Object  ;{{.*}}
// CHECK-NEXT: decl Local(Object)  ;{{.*}}
// CHECK-NEXT: param ParamReferent(Reference) Reference  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B33
// CHECK:  B2
// CHECK-NEXT: construct Local(Object') CObject::CObject [&Local(Object)] throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3 !B31
// CHECK:  B3
// CHECK-NEXT: decl frame Local(Object')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: store bind Local(Reference') [&ParamReferent(Reference)]  ;{{.*}} ctx 3
// CHECK-NEXT: decl frame Local(Reference')  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: construct Local(__promise) NMib::NConcurrency::TCFuture<int>::CPromise::CPromise  ;{{.*}} ctx 4
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B7 !B28
// CHECK:  B7
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: dtor Local(Object) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(Object)  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B10 !B28
// CHECK:  B10
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: %3 = call language NMib::NConcurrency::CInitialSuspend::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: branch %3 -> B12 B11
// CHECK:  B11
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 6
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: call language NMib::NConcurrency::CInitialSuspend::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B12 ~B23
// CHECK:  B12
// CHECK-NEXT: call language NMib::NConcurrency::CInitialSuspend::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: expire maybe Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: expire maybe Temporary#2(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B13
// CHECK:  B13
// CHECK-NEXT: %5 = load Local(Object').Field(m_Value)  ;{{.*}} ctx 7
// CHECK-NEXT: %6 = load Local(Reference')  ;{{.*}} ctx 7
// CHECK-NEXT: %7 = deref %6  ;{{.*}} ctx 7
// CHECK-NEXT: %8 = load %7  ;{{.*}} ctx 7
// CHECK-NEXT: %9 = compute [%5, %8]  ;{{.*}} ctx 7
// CHECK-NEXT: store init Temporary#4(MaterializeTemporaryExpr) [%9]  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::return_value [Local(__promise), &Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B14 !B15
// CHECK:  B14
// CHECK-NEXT: coret  ;{{.*}} ctx 7
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B17
// CHECK:  B15
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B16
// CHECK:  B16
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B17 !B33
// CHECK:  B17
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::final_suspend [Local(__promise)] -> Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: decl Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: %10 = call language std::suspend_never::await_ready [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 9
// CHECK-NEXT: branch %10 -> B19 B18
// CHECK:  B18
// CHECK-NEXT: %11 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%11] -> Temporary#6(CallExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: decl Temporary#6(CallExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: construct Temporary#7(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#6(CallExpr)]  ;{{.*}} ctx 9
// CHECK-NEXT: decl Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#5(MaterializeTemporaryExpr), obj Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 9
// CHECK-NEXT: suspend final  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B19 ~B20
// CHECK:  B19
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 9
// CHECK-NEXT: expire maybe Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: expire maybe Temporary#6(CallExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: expire Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B26
// CHECK:  B20
// CHECK-NEXT: expire Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B21
// CHECK:  B21
// CHECK-NEXT: expire Temporary#6(CallExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B22
// CHECK:  B22
// CHECK-NEXT: expire Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B26
// CHECK:  B23
// CHECK-NEXT: expire Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B24
// CHECK:  B24
// CHECK-NEXT: expire Temporary#2(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B25
// CHECK:  B25
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B26
// CHECK:  B26
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: scopeend Local(Reference')  ;{{.*}}
// CHECK-NEXT: dtor Local(Object') CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(Object')  ;{{.*}}
// CHECK-NEXT: goto -> B27
// CHECK:  B27
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 10
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 10
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 10
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 10
// CHECK-NEXT: goto -> B32
// CHECK:  B28
// CHECK-NEXT: scopeend Local(Reference')  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B29
// CHECK:  B29
// CHECK-NEXT: dtor Local(Object') CObject::~CObject  ;{{.*}} ctx 2
// CHECK-NEXT: scopeend Local(Object')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B30
// CHECK:  B30
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B31
// CHECK:  B31
// CHECK-NEXT: %15 = call language __builtin_coro_frame  ;{{.*}} ctx 11
// CHECK-NEXT: %16 = call language __builtin_coro_free [%15]  ;{{.*}} ctx 11
// CHECK-NEXT: %17 = call language __builtin_coro_size  ;{{.*}} ctx 11
// CHECK-NEXT: call language operator delete [%16, %17]  ;{{.*}} ctx 11
// CHECK-NEXT: goto -> B33
  co_return Object.m_Value + Reference;
}

// Each suspension: a branch on await_ready, the suspension, and an edge to
// the destruction of what is alive there (a local, the awaiter, the temporary
// of the operand), then the frame's end.
TCFuture<int> fg_Suspends() {
// CHECK-LABEL: root fg_Suspends function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 coroutine-part in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B41
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) NMib::NConcurrency::TCFuture<int>::CPromise::CPromise  ;{{.*}} ctx 2
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4 !B38
// CHECK:  B4
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6 !B38
// CHECK:  B6
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call language NMib::NConcurrency::CInitialSuspend::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B8 B7
// CHECK:  B7
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call language NMib::NConcurrency::CInitialSuspend::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8 ~B33
// CHECK:  B8
// CHECK-NEXT: call language NMib::NConcurrency::CInitialSuspend::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: expire maybe Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: expire maybe Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: construct Local(Local) CObject::CObject throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 !B26
// CHECK:  B10
// CHECK-NEXT: decl Local(Local)  ;{{.*}} ctx 5
// CHECK-NEXT: call direct fg_Work -> Temporary#4(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11 !B25
// CHECK:  B11
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %5 = call language NMib::NConcurrency::TCFuture<int>::CPromise::await_transform [Local(__promise), &Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B12 !B24
// CHECK:  B12
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::operator co_await [%5] -> Temporary#5(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B13 !B24
// CHECK:  B13
// CHECK-NEXT: decl Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %6 = call language NMib::NConcurrency::TCAwaiter<int>::await_ready [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %6 -> B15 B14
// CHECK:  B14
// CHECK-NEXT: %7 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%7] -> Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#7(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#6(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language NMib::NConcurrency::TCAwaiter<int>::await_suspend [Temporary#5(MaterializeTemporaryExpr), obj Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend await  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B15 ~B19
// CHECK:  B15
// CHECK-NEXT: %8 = call language NMib::NConcurrency::TCAwaiter<int>::await_resume [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: store init Local(Value) [%8]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Local(Value)  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %9 = load Local(Value)  ;{{.*}} ctx 5
// CHECK-NEXT: %10 = load Local(Local).Field(m_Value)  ;{{.*}} ctx 5
// CHECK-NEXT: %11 = compute [%9, %10]  ;{{.*}} ctx 5
// CHECK-NEXT: store init Temporary#8(MaterializeTemporaryExpr) [%11]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::return_value [Local(__promise), &Temporary#8(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B16 !B17
// CHECK:  B16
// CHECK-NEXT: coret  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: dtor Local(Local) CObject::~CObject  ;{{.*}} ctx 5
// CHECK-NEXT: scopeend Local(Local)  ;{{.*}} ctx 5
// CHECK-NEXT: scopeend Local(Value)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B27
// CHECK:  B17
// CHECK-NEXT: expire Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B18
// CHECK:  B18
// CHECK-NEXT: scopeend Local(Value)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B19
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B20
// CHECK:  B20
// CHECK-NEXT: expire Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B21
// CHECK:  B21
// CHECK-NEXT: expire Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B22
// CHECK:  B22
// CHECK-NEXT: expire Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: dtor Local(Local) CObject::~CObject  ;{{.*}} ctx 5
// CHECK-NEXT: scopeend Local(Local)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B36
// CHECK:  B24
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B25
// CHECK-NEXT: dtor Local(Local) CObject::~CObject  ;{{.*}} ctx 5
// CHECK-NEXT: scopeend Local(Local)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26
// CHECK:  B26
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B27 !B41
// CHECK:  B27
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::final_suspend [Local(__promise)] -> Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: %12 = call language std::suspend_never::await_ready [Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: branch %12 -> B29 B28
// CHECK:  B28
// CHECK-NEXT: %13 = call language __builtin_coro_frame  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%13] -> Temporary#10(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#10(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: construct Temporary#11(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#10(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#11(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#9(MaterializeTemporaryExpr), obj Temporary#11(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: suspend final  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B29 ~B30
// CHECK:  B29
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: expire maybe Temporary#11(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: expire maybe Temporary#10(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: expire Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B36
// CHECK:  B30
// CHECK-NEXT: expire Temporary#11(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B31
// CHECK:  B31
// CHECK-NEXT: expire Temporary#10(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B32
// CHECK:  B32
// CHECK-NEXT: expire Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B36
// CHECK:  B33
// CHECK-NEXT: expire Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B34
// CHECK:  B34
// CHECK-NEXT: expire Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B35
// CHECK:  B35
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B36
// CHECK:  B36
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: goto -> B37
// CHECK:  B37
// CHECK-NEXT: %14 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: %15 = call language __builtin_coro_free [%14]  ;{{.*}} ctx 8
// CHECK-NEXT: %16 = call language __builtin_coro_size  ;{{.*}} ctx 8
// CHECK-NEXT: call language operator delete [%15, %16]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B40
// CHECK:  B38
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B39
// CHECK:  B39
// CHECK-NEXT: %17 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %18 = call language __builtin_coro_free [%17]  ;{{.*}} ctx 9
// CHECK-NEXT: %19 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%18, %19]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B41
  CObject Local;
  int Value = co_await fg_Work();
  co_return Value + Local.m_Value;
}

// await_suspend of bool: false resumes at once.
TCFuture<int> fg_Chooses() { co_return co_await fg_Choosing(); }
// CHECK-LABEL: root fg_Chooses function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 coroutine-part in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B39
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) NMib::NConcurrency::TCFuture<int>::CPromise::CPromise  ;{{.*}} ctx 2
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4 !B36
// CHECK:  B4
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6 !B36
// CHECK:  B6
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call language NMib::NConcurrency::CInitialSuspend::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B8 B7
// CHECK:  B7
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call language NMib::NConcurrency::CInitialSuspend::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8 ~B31
// CHECK:  B8
// CHECK-NEXT: call language NMib::NConcurrency::CInitialSuspend::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: expire maybe Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: expire maybe Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: call direct fg_Choosing -> Temporary#4(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 !B24
// CHECK:  B10
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %5 = call language NMib::NConcurrency::TCFuture<int>::CPromise::await_transform [Local(__promise), &Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11 !B23
// CHECK:  B11
// CHECK-NEXT: %6 = call language CChoosing::await_ready [%5]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %6 -> B17 B12
// CHECK:  B12
// CHECK-NEXT: %7 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%7] -> Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %8 = call language CChoosing::await_suspend [%5, obj Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %8 -> B13 B17
// CHECK:  B13
// CHECK-NEXT: suspend await  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B17 ~B14
// CHECK:  B14
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B15
// CHECK:  B15
// CHECK-NEXT: expire Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B16
// CHECK:  B16
// CHECK-NEXT: expire Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B34
// CHECK:  B17
// CHECK-NEXT: %9 = call language CChoosing::await_resume [%5]  ;{{.*}} ctx 5
// CHECK-NEXT: store init Temporary#7(MaterializeTemporaryExpr) [%9]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#7(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::return_value [Local(__promise), &Temporary#7(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B18 !B19
// CHECK:  B18
// CHECK-NEXT: coret  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#7(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B19
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B20
// CHECK:  B20
// CHECK-NEXT: expire Temporary#7(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B21
// CHECK:  B21
// CHECK-NEXT: expire maybe Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B22
// CHECK:  B22
// CHECK-NEXT: expire maybe Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B24
// CHECK:  B23
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B24
// CHECK:  B24
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B25 !B39
// CHECK:  B25
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::final_suspend [Local(__promise)] -> Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: %10 = call language std::suspend_never::await_ready [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: branch %10 -> B27 B26
// CHECK:  B26
// CHECK-NEXT: %11 = call language __builtin_coro_frame  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%11] -> Temporary#9(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#9(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: construct Temporary#10(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#9(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#10(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#8(MaterializeTemporaryExpr), obj Temporary#10(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: suspend final  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B27 ~B28
// CHECK:  B27
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#8(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: expire maybe Temporary#10(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: expire maybe Temporary#9(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: expire Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B34
// CHECK:  B28
// CHECK-NEXT: expire Temporary#10(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B29
// CHECK:  B29
// CHECK-NEXT: expire Temporary#9(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B30
// CHECK:  B30
// CHECK-NEXT: expire Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B34
// CHECK:  B31
// CHECK-NEXT: expire Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B32
// CHECK:  B32
// CHECK-NEXT: expire Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B33
// CHECK:  B33
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B34
// CHECK:  B34
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: goto -> B35
// CHECK:  B35
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 8
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 8
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B38
// CHECK:  B36
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B37
// CHECK:  B37
// CHECK-NEXT: %15 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %16 = call language __builtin_coro_free [%15]  ;{{.*}} ctx 9
// CHECK-NEXT: %17 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%16, %17]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B39

// An exception out of the body: unhandled_exception, then the final
// suspension.
void fg_Throw();
TCFuture<int> fg_Throws() {
// CHECK-LABEL: root fg_Throws function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 coroutine-part in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B30
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) NMib::NConcurrency::TCFuture<int>::CPromise::CPromise  ;{{.*}} ctx 2
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4 !B27
// CHECK:  B4
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6 !B27
// CHECK:  B6
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call language NMib::NConcurrency::CInitialSuspend::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B8 B7
// CHECK:  B7
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call language NMib::NConcurrency::CInitialSuspend::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8 ~B22
// CHECK:  B8
// CHECK-NEXT: call language NMib::NConcurrency::CInitialSuspend::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: expire maybe Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: expire maybe Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: construct Local(Local) CObject::CObject throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 !B15
// CHECK:  B10
// CHECK-NEXT: decl Local(Local)  ;{{.*}} ctx 5
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11 !B14
// CHECK:  B11
// CHECK-NEXT: store init Temporary#4(MaterializeTemporaryExpr) [num]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::return_value [Local(__promise), &Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B12 !B13
// CHECK:  B12
// CHECK-NEXT: coret  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: dtor Local(Local) CObject::~CObject  ;{{.*}} ctx 5
// CHECK-NEXT: scopeend Local(Local)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B16
// CHECK:  B13
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B14
// CHECK:  B14
// CHECK-NEXT: dtor Local(Local) CObject::~CObject  ;{{.*}} ctx 5
// CHECK-NEXT: scopeend Local(Local)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B15
// CHECK:  B15
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B16 !B30
// CHECK:  B16
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::final_suspend [Local(__promise)] -> Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: %5 = call language std::suspend_never::await_ready [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: branch %5 -> B18 B17
// CHECK:  B17
// CHECK-NEXT: %6 = call language __builtin_coro_frame  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%6] -> Temporary#6(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#6(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: construct Temporary#7(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#6(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#5(MaterializeTemporaryExpr), obj Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: suspend final  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B18 ~B19
// CHECK:  B18
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: expire maybe Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: expire maybe Temporary#6(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: expire Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B25
// CHECK:  B19
// CHECK-NEXT: expire Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B20
// CHECK:  B20
// CHECK-NEXT: expire Temporary#6(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B21
// CHECK:  B21
// CHECK-NEXT: expire Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B25
// CHECK:  B22
// CHECK-NEXT: expire Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: expire Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B24
// CHECK:  B24
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B25
// CHECK:  B25
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: goto -> B26
// CHECK:  B26
// CHECK-NEXT: %7 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: %8 = call language __builtin_coro_free [%7]  ;{{.*}} ctx 8
// CHECK-NEXT: %9 = call language __builtin_coro_size  ;{{.*}} ctx 8
// CHECK-NEXT: call language operator delete [%8, %9]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B29
// CHECK:  B27
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B28
// CHECK:  B28
// CHECK-NEXT: %10 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %11 = call language __builtin_coro_free [%10]  ;{{.*}} ctx 9
// CHECK-NEXT: %12 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%11, %12]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B30
  CObject Local;
  fg_Throw();
  co_return 1;
}

