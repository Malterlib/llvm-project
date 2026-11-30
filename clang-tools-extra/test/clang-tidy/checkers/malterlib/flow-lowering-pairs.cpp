// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope

// Spellings of one operation that lower to the same instructions: a member
// through `.`, through `->` of its address and `.` of the dereferenced
// address; an operator and its call by name; the value in parentheses, after a
// comma, in braces, in a statement expression; a plain and an init capture of
// a lambda called in place; a default argument at two calls; `co_return v`
// and `co_return {v}`. And those that differ, as they must: an assignment
// bound or read; a conditional of equal arms (its branch); a call through a
// local function pointer (`indirect`, which the solver resolves) and directly.
#include "malterlib-concurrency.h"

using NMib::NConcurrency::TCFuture;
struct CValue {
  int m;
  int operator+(int) const;
};
int g_Value;
int fg_Default(int *_pValue = &g_Value);
int fg_Read(int);

// x.m, (&x)->m, (*&x).m: the same place.
int fg_Dot(CValue &x) { return x.m; }
// CHECK-LABEL: root fg_Dot function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(x).Field(m)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_ArrowOfAddress(CValue &x) { return (&x)->m; }
// CHECK-LABEL: root fg_ArrowOfAddress function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(x).Field(m)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_DotOfDeref(CValue &x) { return (*&x).m; }
// CHECK-LABEL: root fg_DotOfDeref function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(x).Field(m)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2

// A member call by its operator, by name, and explicitly by its name.
int fg_Operator(CValue &a) { return a + 1; }
// CHECK-LABEL: root fg_Operator function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(a) a  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct CValue::operator+ [ParamReferent(a), num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B3
int fg_OperatorNamed(CValue &a) { return a.operator+(1); }
// CHECK-LABEL: root fg_OperatorNamed function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(a) a  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct CValue::operator+ [ParamReferent(a), num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B3

// An assignment bound to a reference, used as a value: the same store, its
// result the place.
int fg_AssignBound(int a, int b) { int &r = (a = b); return r; }
// CHECK-LABEL: root fg_AssignBound function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(a) a  ;{{.*}}
// CHECK-NEXT: param Local(b) b  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(b)  ;{{.*}}
// CHECK-NEXT: store assign Local(a) [%1]  ;{{.*}}
// CHECK-NEXT: store bind Local(r) [&Local(a)]  ;{{.*}}
// CHECK-NEXT: decl Local(r)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(r)  ;{{.*}}
// CHECK-NEXT: %3 = deref %2  ;{{.*}}
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: scopeend Local(r)  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_AssignValue(int a, int b) { int v = (a = b); return v; }
// CHECK-LABEL: root fg_AssignValue function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(a) a  ;{{.*}}
// CHECK-NEXT: param Local(b) b  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(b)  ;{{.*}}
// CHECK-NEXT: store assign Local(a) [%1]  ;{{.*}}
// CHECK-NEXT: %2 = load Local(a)  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%2]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %3 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: scopeend Local(v)  ;{{.*}}
// CHECK-NEXT: goto -> B2

// A value, in parentheses, after a comma, in braces, in a statement
// expression, as a conditional's arms.
int fg_Plain(int x) { int v = x; return v; }
// CHECK-LABEL: root fg_Plain function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: scopeend Local(v)  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_Parens(int x) { int v = (x); return v; }
// CHECK-LABEL: root fg_Parens function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: scopeend Local(v)  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_Comma(int x) { int v = (0, x); return v; }
// CHECK-LABEL: root fg_Comma function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: scopeend Local(v)  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_Braces(int x) { int v{x}; return v; }
// CHECK-LABEL: root fg_Braces function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: scopeend Local(v)  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_Statement(int x) { int v = ({ x; }); return v; }
// CHECK-LABEL: root fg_Statement function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: scopeend Local(v)  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_Conditional(bool c, int x) { int v = c ? x : x; return v; }
// CHECK-LABEL: root fg_Conditional function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(c) c  ;{{.*}}
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(c)  ;{{.*}}
// CHECK-NEXT: branch %1 -> B2 B3
// CHECK:  B2
// CHECK-NEXT: %2 = move [Local(x)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: %2 = move [Local(x)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: %3 = load %2  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%3]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %4 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: scopeend Local(v)  ;{{.*}}
// CHECK-NEXT: goto -> B5

// A plain capture and an init capture of the same variable, of a lambda
// called where it is written.
int fg_Capture(int x) { return [x] { return x; }(); }
// CHECK-LABEL: root fg_Capture function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(#0) [%1]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %3 = load Temporary#1(MaterializeTemporaryExpr).Field(#0)  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = move [%3]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B4
int fg_InitCapture(int x) { return [x = x] { return x; }(); }
// CHECK-LABEL: root fg_InitCapture function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(#0) [%1]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %3 = load Temporary#1(MaterializeTemporaryExpr).Field(#0)  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = move [%3]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B4

// A default argument at two call sites: the same instruction at each, which applies the default's root.
int fg_TwoDefaults() { return fg_Default() + fg_Default(); }
// CHECK-LABEL: root fg_TwoDefaults function
// CHECK-NEXT: context 1 default-argument in 0
// CHECK-NEXT: context 2 default-argument in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = default _pValue  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call direct fg_Default [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: %3 = default _pValue  ;{{.*}} ctx 2
// CHECK-NEXT: %4 = call direct fg_Default [%3] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: %5 = compute [%2, %4]  ;{{.*}}
// CHECK-NEXT: ret [%5]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK-LABEL: root fg_Default(_pValue) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [&Global(g_Value)]  ;{{.*}}
// CHECK-NEXT: goto -> B2

// co_return v and co_return {v}, of a promise that takes the value.
struct CTask {
  struct promise_type {
// CHECK-LABEL: root CTask::promise_type::promise_type function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
    CTask get_return_object();
    std::suspend_never initial_suspend();
    std::suspend_never final_suspend() noexcept;
    void return_value(int _Value);
    void unhandled_exception();
  };
};
CTask fg_Coreturn(int v) { co_return v; }
// CHECK-LABEL: root fg_Coreturn function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 coroutine-part in 0
// CHECK-NEXT: context 6 root in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(v) v  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B21
// CHECK:  B2
// CHECK-NEXT: %3 = load Local(v)  ;{{.*}} ctx 2
// CHECK-NEXT: store init Local(v') [%3]  ;{{.*}} ctx 2
// CHECK-NEXT: decl Local(v')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: construct Local(__promise) CTask::promise_type::promise_type  ;{{.*}} ctx 3
// CHECK-NEXT: decl Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language CTask::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B5 !B18
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: call language CTask::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B7 !B18
// CHECK:  B7
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %4 = call language std::suspend_never::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %4 -> B9 B8
// CHECK:  B8
// CHECK-NEXT: %5 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%5] -> Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B9 ~B16
// CHECK:  B9
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10
// CHECK:  B10
// CHECK-NEXT: %6 = load Local(v')  ;{{.*}} ctx 6
// CHECK-NEXT: call language CTask::promise_type::return_value [Local(__promise), %6] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B11 !B12
// CHECK:  B11
// CHECK-NEXT: coret  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B13
// CHECK:  B12
// CHECK-NEXT: call language CTask::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B13 !B21
// CHECK:  B13
// CHECK-NEXT: call language CTask::promise_type::final_suspend [Local(__promise)] -> Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: %7 = call language std::suspend_never::await_ready [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: branch %7 -> B15 B14
// CHECK:  B14
// CHECK-NEXT: %8 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%8] -> Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#4(MaterializeTemporaryExpr), obj Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: suspend final  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B15 ~B16
// CHECK:  B15
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B16
// CHECK:  B16
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: scopeend Local(v')  ;{{.*}}
// CHECK-NEXT: goto -> B17
// CHECK:  B17
// CHECK-NEXT: %9 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %10 = call language __builtin_coro_free [%9]  ;{{.*}} ctx 9
// CHECK-NEXT: %11 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%10, %11]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B20
// CHECK:  B18
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B19
// CHECK:  B19
// CHECK-NEXT: scopeend Local(v')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B21
CTask fg_CoreturnBraces(int v) { co_return {v}; }
// CHECK-LABEL: root fg_CoreturnBraces function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 coroutine-part in 0
// CHECK-NEXT: context 6 root in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(v) v  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B21
// CHECK:  B2
// CHECK-NEXT: %3 = load Local(v)  ;{{.*}} ctx 2
// CHECK-NEXT: store init Local(v') [%3]  ;{{.*}} ctx 2
// CHECK-NEXT: decl Local(v')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: construct Local(__promise) CTask::promise_type::promise_type  ;{{.*}} ctx 3
// CHECK-NEXT: decl Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language CTask::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B5 !B18
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: call language CTask::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B7 !B18
// CHECK:  B7
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %4 = call language std::suspend_never::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %4 -> B9 B8
// CHECK:  B8
// CHECK-NEXT: %5 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%5] -> Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B9 ~B16
// CHECK:  B9
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10
// CHECK:  B10
// CHECK-NEXT: %6 = load Local(v')  ;{{.*}} ctx 6
// CHECK-NEXT: call language CTask::promise_type::return_value [Local(__promise), %6] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B11 !B12
// CHECK:  B11
// CHECK-NEXT: coret  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B13
// CHECK:  B12
// CHECK-NEXT: call language CTask::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B13 !B21
// CHECK:  B13
// CHECK-NEXT: call language CTask::promise_type::final_suspend [Local(__promise)] -> Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: %7 = call language std::suspend_never::await_ready [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: branch %7 -> B15 B14
// CHECK:  B14
// CHECK-NEXT: %8 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%8] -> Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#4(MaterializeTemporaryExpr), obj Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: suspend final  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B15 ~B16
// CHECK:  B15
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B16
// CHECK:  B16
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: scopeend Local(v')  ;{{.*}}
// CHECK-NEXT: goto -> B17
// CHECK:  B17
// CHECK-NEXT: %9 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %10 = call language __builtin_coro_free [%9]  ;{{.*}} ctx 9
// CHECK-NEXT: %11 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%10, %11]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B20
// CHECK:  B18
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B19
// CHECK:  B19
// CHECK-NEXT: scopeend Local(v')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B21

// A call through a local function pointer and directly.
int fg_Through(int x) { int (*pRead)(int) = &fg_Read; return pRead(x); }
// CHECK-LABEL: root fg_Through function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: formfn fg_Read  ;{{.*}}
// CHECK-NEXT: store init Local(pRead) [fn fg_Read]  ;{{.*}}
// CHECK-NEXT: decl Local(pRead)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(pRead)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %3 = call indirect via %1 [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: scopeend Local(pRead)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: scopeend Local(pRead)  ;{{.*}}
// CHECK-NEXT: goto -> B5
int fg_Direct(int x) { return fg_Read(x); }
// CHECK-LABEL: root fg_Direct function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %2 = call direct fg_Read [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B3

