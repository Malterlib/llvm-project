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
// CHECK-LABEL: root CValue::CValue function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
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
// CHECK-NEXT: decl Local(a)  ;{{.*}}
// CHECK-NEXT: param Local(b) b  ;{{.*}}
// CHECK-NEXT: decl Local(b)  ;{{.*}}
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
// CHECK-NEXT: ends [Local(r)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_AssignValue(int a, int b) { int v = (a = b); return v; }
// CHECK-LABEL: root fg_AssignValue function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(a) a  ;{{.*}}
// CHECK-NEXT: decl Local(a)  ;{{.*}}
// CHECK-NEXT: param Local(b) b  ;{{.*}}
// CHECK-NEXT: decl Local(b)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(b)  ;{{.*}}
// CHECK-NEXT: store assign Local(a) [%1]  ;{{.*}}
// CHECK-NEXT: %2 = load Local(a)  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%2]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %3 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: ends [Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B2

// A value, in parentheses, after a comma, in braces, in a statement
// expression, as a conditional's arms.
int fg_Plain(int x) { int v = x; return v; }
// CHECK-LABEL: root fg_Plain function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: ends [Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_Parens(int x) { int v = (x); return v; }
// CHECK-LABEL: root fg_Parens function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: ends [Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_Comma(int x) { int v = (0, x); return v; }
// CHECK-LABEL: root fg_Comma function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: ends [Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_Braces(int x) { int v{x}; return v; }
// CHECK-LABEL: root fg_Braces function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: ends [Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_Statement(int x) { int v = ({ x; }); return v; }
// CHECK-LABEL: root fg_Statement function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: ends [Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_Conditional(bool c, int x) { int v = c ? x : x; return v; }
// CHECK-LABEL: root fg_Conditional function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(c) c  ;{{.*}}
// CHECK-NEXT: decl Local(c)  ;{{.*}}
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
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
// CHECK-NEXT: ends [Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B5

// A plain capture and an init capture of the same variable, of a lambda
// called where it is written.
int fg_Capture(int x) { return [x] { return x; }(); }
// CHECK-LABEL: root fg_Capture function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(x) [%1]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %3 = load Temporary#1(MaterializeTemporaryExpr).Field(x)  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = move [%3]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
int fg_InitCapture(int x) { return [x = x] { return x; }(); }
// CHECK-LABEL: root fg_InitCapture function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(x) [%1]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %3 = load Temporary#1(MaterializeTemporaryExpr).Field(x)  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = move [%3]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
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
// CHECK-NEXT: context 10 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(v) v  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B25
// CHECK:  B2
// CHECK-NEXT: %3 = load Local(v)  ;{{.*}} ctx 2
// CHECK-NEXT: store init Local(v') [%3]  ;{{.*}} ctx 2
// CHECK-NEXT: decl frame Local(v')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: construct Local(__promise) CTask::promise_type::promise_type  ;{{.*}} ctx 3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language CTask::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B5 !B22
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: ends [Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: call language CTask::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B8 !B21
// CHECK:  B8
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %4 = call language std::suspend_never::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %4 -> B10 B9
// CHECK:  B9
// CHECK-NEXT: %5 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%5] -> Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 ~B18
// CHECK:  B10
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr), maybe Temporary#2(CallExpr), maybe Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11
// CHECK:  B11
// CHECK-NEXT: %6 = load Local(v')  ;{{.*}} ctx 6
// CHECK-NEXT: call language CTask::promise_type::return_value [Local(__promise), %6] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B12 !B13
// CHECK:  B12
// CHECK-NEXT: coret  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B14
// CHECK:  B13
// CHECK-NEXT: call language CTask::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B14 !B25
// CHECK:  B14
// CHECK-NEXT: call language CTask::promise_type::final_suspend [Local(__promise)] -> Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: %7 = call language std::suspend_never::await_ready [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: branch %7 -> B16 B15
// CHECK:  B15
// CHECK-NEXT: %8 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%8] -> Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#4(MaterializeTemporaryExpr), obj Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: suspend final  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B16 ~B17
// CHECK:  B16
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: ends [Temporary#4(MaterializeTemporaryExpr), maybe Temporary#5(CallExpr), maybe Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B19
// CHECK:  B17
// CHECK-NEXT: ends unwinding [Temporary#4(MaterializeTemporaryExpr), Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B19
// CHECK:  B18
// CHECK-NEXT: ends unwinding [Temporary#1(MaterializeTemporaryExpr), Temporary#2(CallExpr), Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B19
// CHECK:  B19
// CHECK-NEXT: ends [Local(__promise), Local(v')]  ;{{.*}}
// CHECK-NEXT: goto -> B20
// CHECK:  B20
// CHECK-NEXT: %9 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %10 = call language __builtin_coro_free [%9]  ;{{.*}} ctx 9
// CHECK-NEXT: %11 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%10, %11]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B24
// CHECK:  B21
// CHECK-NEXT: ends unwinding [Local(__promise), Local(v')]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B23
// CHECK:  B22
// CHECK-NEXT: ends unwinding [Local(__promise), Local(v')]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 10
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 10
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 10
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 10
// CHECK-NEXT: goto -> B25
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
// CHECK-NEXT: context 10 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(v) v  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B25
// CHECK:  B2
// CHECK-NEXT: %3 = load Local(v)  ;{{.*}} ctx 2
// CHECK-NEXT: store init Local(v') [%3]  ;{{.*}} ctx 2
// CHECK-NEXT: decl frame Local(v')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: construct Local(__promise) CTask::promise_type::promise_type  ;{{.*}} ctx 3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language CTask::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B5 !B22
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: ends [Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: call language CTask::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B8 !B21
// CHECK:  B8
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %4 = call language std::suspend_never::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %4 -> B10 B9
// CHECK:  B9
// CHECK-NEXT: %5 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%5] -> Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 ~B18
// CHECK:  B10
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr), maybe Temporary#2(CallExpr), maybe Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11
// CHECK:  B11
// CHECK-NEXT: %6 = load Local(v')  ;{{.*}} ctx 6
// CHECK-NEXT: call language CTask::promise_type::return_value [Local(__promise), %6] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B12 !B13
// CHECK:  B12
// CHECK-NEXT: coret  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B14
// CHECK:  B13
// CHECK-NEXT: call language CTask::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B14 !B25
// CHECK:  B14
// CHECK-NEXT: call language CTask::promise_type::final_suspend [Local(__promise)] -> Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: %7 = call language std::suspend_never::await_ready [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: branch %7 -> B16 B15
// CHECK:  B15
// CHECK-NEXT: %8 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::coroutine_handle<CTask::promise_type>::from_address [%8] -> Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#4(MaterializeTemporaryExpr), obj Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: suspend final  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B16 ~B17
// CHECK:  B16
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: ends [Temporary#4(MaterializeTemporaryExpr), maybe Temporary#5(CallExpr), maybe Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B19
// CHECK:  B17
// CHECK-NEXT: ends unwinding [Temporary#4(MaterializeTemporaryExpr), Temporary#5(CallExpr), Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B19
// CHECK:  B18
// CHECK-NEXT: ends unwinding [Temporary#1(MaterializeTemporaryExpr), Temporary#2(CallExpr), Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B19
// CHECK:  B19
// CHECK-NEXT: ends [Local(__promise), Local(v')]  ;{{.*}}
// CHECK-NEXT: goto -> B20
// CHECK:  B20
// CHECK-NEXT: %9 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %10 = call language __builtin_coro_free [%9]  ;{{.*}} ctx 9
// CHECK-NEXT: %11 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%10, %11]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B24
// CHECK:  B21
// CHECK-NEXT: ends unwinding [Local(__promise), Local(v')]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B23
// CHECK:  B22
// CHECK-NEXT: ends unwinding [Local(__promise), Local(v')]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 10
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 10
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 10
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 10
// CHECK-NEXT: goto -> B25

// A call through a local function pointer and directly.
int fg_Through(int x) { int (*pRead)(int) = &fg_Read; return pRead(x); }
// CHECK-LABEL: root fg_Through function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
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
// CHECK-NEXT: ends [Local(pRead)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: ends unwinding [Local(pRead)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
int fg_Direct(int x) { return fg_Read(x); }
// CHECK-LABEL: root fg_Direct function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %2 = call direct fg_Read [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B3

// The first review's spelling pairs (its §2), each alike or with the
// difference stated.

// A scalar initialized in a variable, on the heap, and in an aggregate on the
// heap: each stores the value.
struct CPointer {
  int *m_pValue;
};
int *fg_InitVariable(int *p) { int *pValue(p); return pValue; }
// CHECK-LABEL: root fg_InitVariable function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: store init Local(pValue) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(pValue)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(pValue)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: ends [Local(pValue)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
int **fg_InitHeap(int *p) { return new int *(p); }
// CHECK-LABEL: root fg_InitHeap function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language operator new [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: %2 = load Local(p)  ;{{.*}}
// CHECK-NEXT: store init Heap#1(CXXNewExpr) [%2]  ;{{.*}}
// CHECK-NEXT: decl kept Heap#1(CXXNewExpr)  ;{{.*}}
// CHECK-NEXT: ret [&Heap#1(CXXNewExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B3
CPointer *fg_InitHeapAggregate(int *p) { return new CPointer{p}; }
// CHECK-LABEL: root fg_InitHeapAggregate function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language operator new [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: %2 = load Local(p)  ;{{.*}}
// CHECK-NEXT: store init Heap#1(CXXNewExpr).Field(m_pValue) [%2]  ;{{.*}}
// CHECK-NEXT: decl kept Heap#1(CXXNewExpr)  ;{{.*}}
// CHECK-NEXT: ret [&Heap#1(CXXNewExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B3

// A member function with an explicit object by reference and by value: the
// object once, by reference its place, by value the argument made of it.
struct CSelfTaking {
// CHECK-LABEL: root CSelfTaking::CSelfTaking function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(#param0)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(#param0).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: store init This.Field(m_Value) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B2
  int m_Value;
  int f_Reference(this CSelfTaking &_Self, int _Add);
  int f_Value(this CSelfTaking _Self, int _Add);
};
int fg_ExplicitReference(CSelfTaking &x) { return x.f_Reference(1); }
// CHECK-LABEL: root fg_ExplicitReference function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct CSelfTaking::f_Reference [ParamReferent(x), num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B3
int fg_ExplicitValue(CSelfTaking &x) { return x.f_Value(1); }
// CHECK-LABEL: root fg_ExplicitValue function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(CXXConstructExpr) CSelfTaking::CSelfTaking [&ParamReferent(x)]  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(CXXConstructExpr)  ;{{.*}}
// CHECK-NEXT: %1 = call direct CSelfTaking::f_Value [obj Temporary#1(CXXConstructExpr), num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(CXXConstructExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: ends unwinding [Temporary#1(CXXConstructExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5

// A delegating and an inheriting constructor: each passes the values of
// by-value parameters.
struct CTarget {
  CTarget(int *_pValue, int _Value);
  CTarget(int *_pValue) : CTarget(_pValue, 1) {}
// CHECK-LABEL: root CTarget::CTarget function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_pValue) _pValue  ;{{.*}}
// CHECK-NEXT: decl Local(_pValue)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_pValue)  ;{{.*}}
// CHECK-NEXT: construct This CTarget::CTarget [%1, num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: initdone This  ;{{.*}}
// CHECK-NEXT: goto -> B3
};
struct CInheritsTarget : CTarget {
  using CTarget::CTarget;
// CHECK-LABEL: root CInheritsTarget::CTarget function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(#param0)  ;{{.*}}
// CHECK-NEXT: decl Local(#param0)  ;{{.*}}
// CHECK-NEXT: param Local(#param1)  ;{{.*}}
// CHECK-NEXT: decl Local(#param1)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(#param0)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(#param1)  ;{{.*}}
// CHECK-NEXT: construct inherited This.Base(CTarget) CTarget::CTarget [%1, %2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: initdone This.Base(CTarget)  ;{{.*}}
// CHECK-NEXT: goto -> B3
};
void fg_Inherits(int *p) { CInheritsTarget Made(p, 2); }
// CHECK-LABEL: root fg_Inherits function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: construct Local(Made) CInheritsTarget::CTarget [%1, num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: decl Local(Made)  ;{{.*}}
// CHECK-NEXT: ends [Local(Made)]  ;{{.*}}
// CHECK-NEXT: goto -> B3

// `delete`, an explicit destructor call, a pseudo destructor call: each ends
// the object's lifetime, the first two after its destructor.
struct CDestroyed {
// CHECK-LABEL: root CDestroyed::CDestroyed function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
  ~CDestroyed();
};
void fg_Delete(CDestroyed *p) { delete p; }
// CHECK-LABEL: root fg_Delete function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: ends [%2 CDestroyed::~CDestroyed]  ;{{.*}}
// CHECK-NEXT: %3 = deref %1  ;{{.*}}
// CHECK-NEXT: endlife %3  ;{{.*}}
// CHECK-NEXT: call language operator delete [%1, num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
void fg_ExplicitDestructor(CDestroyed *p) { p->~CDestroyed(); }
// CHECK-LABEL: root fg_ExplicitDestructor function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: call direct CDestroyed::~CDestroyed [%2]  ;{{.*}}
// CHECK-NEXT: endlife %2  ;{{.*}}
// CHECK-NEXT: goto -> B2
void fg_PseudoDestructor(int *p) { using CInt = int; p->~CInt(); }
// CHECK-LABEL: root fg_PseudoDestructor function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: endlife %2  ;{{.*}}
// CHECK-NEXT: goto -> B2

// const_cast with reinterpret_cast, and one C-style cast doing both: each
// removes const (`unconst`), and changes the type (`bits`).
char *fg_TwoCasts(const int *p) { return reinterpret_cast<char *>(const_cast<int *>(p)); }
// CHECK-LABEL: root fg_TwoCasts function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = ptr unconst [%1]  ;{{.*}}
// CHECK-NEXT: %3 = ptr bits [%2]  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B2
char *fg_OneCast(const int *p) { return (char *)p; }
// CHECK-LABEL: root fg_OneCast function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = ptr bits [%1]  ;{{.*}}
// CHECK-NEXT: %3 = ptr unconst [%2]  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B2

// A local and a static local initialized by a conditional: both branch.
int fg_ConditionalLocal(bool c) { int v = c ? fg_Read(1) : fg_Read(2); return v; }
// CHECK-LABEL: root fg_ConditionalLocal function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(c) c  ;{{.*}}
// CHECK-NEXT: decl Local(c)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(c)  ;{{.*}}
// CHECK-NEXT: branch %1 -> B2 B4
// CHECK:  B2
// CHECK-NEXT: %4 = call direct fg_Read [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B8
// CHECK:  B3
// CHECK-NEXT: %3 = move [%4]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B4
// CHECK-NEXT: %2 = call direct fg_Read [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B8
// CHECK:  B5
// CHECK-NEXT: %3 = move [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: store init Local(v) [%3]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %5 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%5]  ;{{.*}}
// CHECK-NEXT: ends [Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
int fg_ConditionalStatic(bool c) { static int s = c ? fg_Read(1) : fg_Read(2); return s; }
// CHECK-LABEL: root fg_ConditionalStatic function
// CHECK-NEXT: context 1 static-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(c) c  ;{{.*}}
// CHECK-NEXT: decl Local(c)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: goto -> B2 B2
// CHECK:  B2
// CHECK-NEXT: once Global(s) -> B3 B9
// CHECK:  B3
// CHECK-NEXT: %1 = load Local(c)  ;{{.*}} ctx 1
// CHECK-NEXT: branch %1 -> B4 B6
// CHECK:  B4
// CHECK-NEXT: %4 = call direct fg_Read [num] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B5 !B11
// CHECK:  B5
// CHECK-NEXT: %3 = move [%4]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B8
// CHECK:  B6
// CHECK-NEXT: %2 = call direct fg_Read [num] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B7 !B11
// CHECK:  B7
// CHECK-NEXT: %3 = move [%2]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: store init Global(s) [%3]  ;{{.*}}
// CHECK-NEXT: decl kept Global(s)  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: %5 = load Global(s)  ;{{.*}}
// CHECK-NEXT: ret [%5]  ;{{.*}}
// CHECK-NEXT: goto -> B10

// A class value given to co_yield and to co_return: each initializes the
// parameter of the promise's function, a temporary.
struct CYieldTask {
  struct promise_type {
// CHECK-LABEL: root CYieldTask::promise_type::promise_type function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
    CYieldTask get_return_object();
    std::suspend_never initial_suspend();
    std::suspend_never final_suspend() noexcept;
    std::suspend_never yield_value(CPointer _Value);
    void return_value(CPointer _Value);
    void unhandled_exception();
  };
};
CYieldTask fg_Yield(int *p) { co_yield CPointer{p}; co_return CPointer{p}; }
// CHECK-LABEL: root fg_Yield function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 coroutine-part in 0
// CHECK-NEXT: context 6 root in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK-NEXT: context 10 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B31
// CHECK:  B2
// CHECK-NEXT: %3 = load Local(p)  ;{{.*}} ctx 2
// CHECK-NEXT: store init Local(p') [%3]  ;{{.*}} ctx 2
// CHECK-NEXT: decl frame Local(p')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: construct Local(__promise) CYieldTask::promise_type::promise_type  ;{{.*}} ctx 3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language CYieldTask::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B5 !B28
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: ends [Local(p)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: call language CYieldTask::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B8 !B27
// CHECK:  B8
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %4 = call language std::suspend_never::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %4 -> B10 B9
// CHECK:  B9
// CHECK-NEXT: %5 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<CYieldTask::promise_type>::from_address [%5] -> Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 ~B24
// CHECK:  B10
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr), maybe Temporary#2(CallExpr), maybe Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11
// CHECK:  B11
// CHECK-NEXT: %6 = load Local(p')  ;{{.*}} ctx 6
// CHECK-NEXT: store init Temporary#4(CXXFunctionalCastExpr).Field(m_pValue) [%6]  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#4(CXXFunctionalCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: call language CYieldTask::promise_type::yield_value [Local(__promise), obj Temporary#4(CXXFunctionalCastExpr)] -> Temporary#5(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B12 !B18
// CHECK:  B12
// CHECK-NEXT: decl Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: %7 = call language std::suspend_never::await_ready [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: branch %7 -> B14 B13
// CHECK:  B13
// CHECK-NEXT: %8 = call language __builtin_coro_frame  ;{{.*}} ctx 6
// CHECK-NEXT: call language std::coroutine_handle<CYieldTask::promise_type>::from_address [%8] -> Temporary#6(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#6(CallExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: construct Temporary#7(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#6(CallExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#5(MaterializeTemporaryExpr), obj Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: suspend yield  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B14 ~B17
// CHECK:  B14
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: ends [Temporary#4(CXXFunctionalCastExpr), Temporary#5(MaterializeTemporaryExpr), maybe Temporary#6(CallExpr), maybe Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: %9 = load Local(p')  ;{{.*}} ctx 6
// CHECK-NEXT: store init Temporary#8(CXXFunctionalCastExpr).Field(m_pValue) [%9]  ;{{.*}} ctx 6
// CHECK-NEXT: decl Temporary#8(CXXFunctionalCastExpr)  ;{{.*}} ctx 6
// CHECK-NEXT: call language CYieldTask::promise_type::return_value [Local(__promise), obj Temporary#8(CXXFunctionalCastExpr)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B15 !B16
// CHECK:  B15
// CHECK-NEXT: coret  ;{{.*}} ctx 6
// CHECK-NEXT: ends [Temporary#8(CXXFunctionalCastExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B20
// CHECK:  B16
// CHECK-NEXT: ends unwinding [Temporary#8(CXXFunctionalCastExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B19
// CHECK:  B17
// CHECK-NEXT: ends unwinding [Temporary#4(CXXFunctionalCastExpr), Temporary#5(MaterializeTemporaryExpr), Temporary#6(CallExpr), Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B25
// CHECK:  B18
// CHECK-NEXT: ends unwinding [Temporary#4(CXXFunctionalCastExpr)]  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B19
// CHECK:  B19
// CHECK-NEXT: call language CYieldTask::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B20 !B31
// CHECK:  B20
// CHECK-NEXT: call language CYieldTask::promise_type::final_suspend [Local(__promise)] -> Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: %10 = call language std::suspend_never::await_ready [Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: branch %10 -> B22 B21
// CHECK:  B21
// CHECK-NEXT: %11 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::coroutine_handle<CYieldTask::promise_type>::from_address [%11] -> Temporary#10(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#10(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: construct Temporary#11(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#10(CallExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#11(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#9(MaterializeTemporaryExpr), obj Temporary#11(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: suspend final  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B22 ~B23
// CHECK:  B22
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: ends [Temporary#9(MaterializeTemporaryExpr), maybe Temporary#10(CallExpr), maybe Temporary#11(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B25
// CHECK:  B23
// CHECK-NEXT: ends unwinding [Temporary#10(CallExpr), Temporary#11(ImplicitCastExpr), Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B25
// CHECK:  B24
// CHECK-NEXT: ends unwinding [Temporary#1(MaterializeTemporaryExpr), Temporary#2(CallExpr), Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B25
// CHECK:  B25
// CHECK-NEXT: ends [Local(__promise), Local(p')]  ;{{.*}}
// CHECK-NEXT: goto -> B26
// CHECK:  B26
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 9
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B30
// CHECK:  B27
// CHECK-NEXT: ends unwinding [Local(__promise), Local(p')]  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B29
// CHECK:  B28
// CHECK-NEXT: ends unwinding [Local(__promise), Local(p')]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B29
// CHECK:  B29
// CHECK-NEXT: %15 = call language __builtin_coro_frame  ;{{.*}} ctx 10
// CHECK-NEXT: %16 = call language __builtin_coro_free [%15]  ;{{.*}} ctx 10
// CHECK-NEXT: %17 = call language __builtin_coro_size  ;{{.*}} ctx 10
// CHECK-NEXT: call language operator delete [%16, %17]  ;{{.*}} ctx 10
// CHECK-NEXT: goto -> B31

// A local and a global initialized by a call: the call makes the object,
// which the local's scope ends and the global's initializer doesn't.
struct CMade {
  CMade(int *);
  ~CMade();
};
CMade fg_Make(int *);
int g_Made;
void fg_MadeLocal() { CMade Made = fg_Make(&g_Made); }
// CHECK-LABEL: root fg_MadeLocal function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Make [&Global(g_Made)] -> Local(Made) throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: decl Local(Made)  ;{{.*}}
// CHECK-NEXT: ends [Local(Made) CMade::~CMade]  ;{{.*}}
// CHECK-NEXT: goto -> B3
CMade g_MadeGlobal = fg_Make(&g_Made);
// CHECK-LABEL: root g_MadeGlobal initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Make [&Global(g_Made)] -> Global(g_MadeGlobal) throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: decl kept Global(g_MadeGlobal)  ;{{.*}}
// CHECK-NEXT: goto -> B3

// `this` in a lambda called in place in a member function, and in one in a
// lambda that leaves: the object, the second through the pointer the closure
// holds.
struct CMember {
  int m_Value;
  void f_InPlace() { [&] { m_Value = 1; }(); }
// CHECK-LABEL: root CMember::f_InPlace function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(this) [&This]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: store assign This.Field(m_Value) [num]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
  void f_InLeaving();
};
void fg_Keep(void *);
void CMember::f_InLeaving() {
// CHECK-LABEL: root CMember::f_InLeaving function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(fLeaves).Field(this) [&This]  ;{{.*}}
// CHECK-NEXT: mkclosure leaves Local(fLeaves) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Local(fLeaves)  ;{{.*}}
// CHECK-NEXT: %1 = ptr bits [&Local(fLeaves)]  ;{{.*}}
// CHECK-NEXT: call direct fg_Keep [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(fLeaves)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: ends unwinding [Local(fLeaves)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
  auto fLeaves = [this] { [&] { m_Value = 1; }(); };
// CHECK-LABEL: root CMember::f_InLeaving()::(lambda)::operator() lambda
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load This.Field(this)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(this) [%1]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %2 = load This.Field(this)  ;{{.*}} ctx 1
// CHECK-NEXT: %3 = deref %2  ;{{.*}} ctx 1
// CHECK-NEXT: %4 = field %3 m_Value  ;{{.*}} ctx 1
// CHECK-NEXT: store assign %4 [num]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
  fg_Keep(&fLeaves);
}

// A capture by reference and an init-capture by reference of a lambda
// called in place: the first the variable, the second the member that refers
// to it.
int fg_CaptureReference(int b) { return [&b] { return b; }(); }
// CHECK-LABEL: root fg_CaptureReference function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(b) b  ;{{.*}}
// CHECK-NEXT: decl Local(b)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store bind Temporary#1(MaterializeTemporaryExpr).Field(b) [&Local(b)]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %2 = load Local(b)  ;{{.*}} ctx 1
// CHECK-NEXT: %1 = move [%2]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
int fg_InitCaptureReference(int b) { return [&y = b] { return y; }(); }
// CHECK-LABEL: root fg_InitCaptureReference function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(b) b  ;{{.*}}
// CHECK-NEXT: decl Local(b)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store bind Temporary#1(MaterializeTemporaryExpr).Field(y) [&Local(b)]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %2 = load Temporary#1(MaterializeTemporaryExpr).Field(y)  ;{{.*}} ctx 1
// CHECK-NEXT: %3 = deref %2  ;{{.*}} ctx 1
// CHECK-NEXT: %4 = load %3  ;{{.*}} ctx 1
// CHECK-NEXT: %1 = move [%4]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4

// A reference bound to a temporary, and to a member of one: the temporary
// destroyed at the reference's end by its own type.
struct CWithMember {
  CWithMember();
  ~CWithMember();
  int m_Value;
};
int fg_BoundWhole() { const CWithMember &r = CWithMember(); return r.m_Value; }
// CHECK-LABEL: root fg_BoundWhole function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CWithMember::CWithMember throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: store bind Local(r) [&Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: decl Local(r)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(r)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = field %2 m_Value  ;{{.*}}
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: ends [Local(r), Temporary#1(MaterializeTemporaryExpr) CWithMember::~CWithMember]  ;{{.*}}
// CHECK-NEXT: goto -> B3
int fg_BoundMember() { const int &r = CWithMember().m_Value; return r; }
// CHECK-LABEL: root fg_BoundMember function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CWithMember::CWithMember throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: store bind Local(r) [&Temporary#1(MaterializeTemporaryExpr).Field(m_Value)]  ;{{.*}}
// CHECK-NEXT: decl Local(r)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(r)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = load %2  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: ends [Local(r), Temporary#1(MaterializeTemporaryExpr) CWithMember::~CWithMember]  ;{{.*}}
// CHECK-NEXT: goto -> B3

// An array new of a count, and of braces: the elements at `Elem(*)`, the
// written ones at their index.
CDestroyed *fg_NewCount(unsigned long n) { return new CDestroyed[n]; }
// CHECK-LABEL: root fg_NewCount function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(n) n  ;{{.*}}
// CHECK-NEXT: decl Local(n)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(n)  ;{{.*}}
// CHECK-NEXT: %2 = call language operator new[] [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: construct Heap#1(CXXNewExpr).Elem(*) CDestroyed::CDestroyed  ;{{.*}}
// CHECK-NEXT: decl kept Heap#1(CXXNewExpr)  ;{{.*}}
// CHECK-NEXT: ret [&Heap#1(CXXNewExpr).Elem(0)]  ;{{.*}}
// CHECK-NEXT: goto -> B3
int *fg_NewBraces(int *p) { return new int[3]{*p, 1}; }
// CHECK-LABEL: root fg_NewBraces function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = compute [num]  ;{{.*}}
// CHECK-NEXT: %2 = call language operator new[] [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: %3 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %4 = deref %3  ;{{.*}}
// CHECK-NEXT: %5 = load %4  ;{{.*}}
// CHECK-NEXT: store init Heap#1(CXXNewExpr).Elem(0) [%5]  ;{{.*}}
// CHECK-NEXT: store init Heap#1(CXXNewExpr).Elem(1) [num]  ;{{.*}}
// CHECK-NEXT: store init Heap#1(CXXNewExpr).Elem(*) [num]  ;{{.*}}
// CHECK-NEXT: decl kept Heap#1(CXXNewExpr)  ;{{.*}}
// CHECK-NEXT: ret [&Heap#1(CXXNewExpr).Elem(0)]  ;{{.*}}
// CHECK-NEXT: goto -> B3

// An exception in a `try`, in a lambda called in place in it, in a default
// argument there: each goes to the handler.
void fg_Throws();
void fg_ThrowingDefault(int = (fg_Throws(), 1));
int fg_TryDirect() { try { fg_Throws(); } catch (...) { return 1; } return 0; }
// CHECK-LABEL: root fg_TryDirect function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Throws throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4
// CHECK:  B4
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B5
int fg_TryLambda() { try { [] { fg_Throws(); }(); } catch (...) { return 1; } return 0; }
// CHECK-LABEL: root fg_TryLambda function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: call direct fg_Throws throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B5
// CHECK-NEXT: ends unwinding [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: dispatch -> B7
// CHECK:  B7
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B8
int fg_TryDefault() { try { fg_ThrowingDefault(); } catch (...) { return 1; } return 0; }
// CHECK-LABEL: root fg_TryDefault function
// CHECK-NEXT: context 1 default-argument in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = default  throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: call direct fg_ThrowingDefault [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B4
// CHECK-NEXT: dispatch -> B5
// CHECK:  B5
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK-LABEL: root fg_ThrowingDefault(#param0) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Throws throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B3

// An element by index and through pointer arithmetic: different, as they
// must be: the index a static place, the arithmetic a `ptradd` whose result
// the solver steps by `Elem(*)` in place of the element it was at.
int fg_Index(int (&a)[4], int i) { return a[i]; }
// CHECK-LABEL: root fg_Index function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(a) a  ;{{.*}}
// CHECK-NEXT: param Local(i) i  ;{{.*}}
// CHECK-NEXT: decl Local(i)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(i)  ;{{.*}}
// CHECK-NEXT: %2 = load ParamReferent(a).Elem(*)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_Arithmetic(int (&a)[4], int i) { return *(a + i); }
// CHECK-LABEL: root fg_Arithmetic function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(a) a  ;{{.*}}
// CHECK-NEXT: param Local(i) i  ;{{.*}}
// CHECK-NEXT: decl Local(i)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(i)  ;{{.*}}
// CHECK-NEXT: %2 = ptradd [&ParamReferent(a).Elem(0), %1]  ;{{.*}}
// CHECK-NEXT: %3 = deref %2  ;{{.*}}
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: goto -> B2

// A const view of the same type, and of another: each marked `ptr const`.
void fg_View(const void *);
const int *fg_SameConst(int *p) { const int *pConst = p; return pConst; }
// CHECK-LABEL: root fg_SameConst function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = ptr const [%1]  ;{{.*}}
// CHECK-NEXT: store init Local(pConst) [%2]  ;{{.*}}
// CHECK-NEXT: decl Local(pConst)  ;{{.*}}
// CHECK-NEXT: %3 = load Local(pConst)  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: ends [Local(pConst)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
void fg_OtherConst(int *p) { fg_View((const void *)p); }
// CHECK-LABEL: root fg_OtherConst function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = ptr bits [%1]  ;{{.*}}
// CHECK-NEXT: %3 = ptr const [%2]  ;{{.*}}
// CHECK-NEXT: call direct fg_View [%3] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3

// A conversion operator called by name, and by a condition: `direct` and
// `language` as they must be, both bound by declaration.
struct CTruth {
  explicit operator bool() const;
};
bool fg_ByName(CTruth &x) { return x.operator bool(); }
// CHECK-LABEL: root fg_ByName function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct CTruth::operator bool [ParamReferent(x)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B3
bool fg_ByCondition(CTruth &x) { if (x) return true; return false; }
// CHECK-LABEL: root fg_ByCondition function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language CTruth::operator bool [ParamReferent(x)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: branch %1 -> B3 B4
// CHECK:  B3
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B5

// The pairs of the second review of the lowering. A local reference and a
// static one: each a slot holding the address.
int g_Other;
void fg_LocalReference() { int &r = g_Other; r = 1; }
// CHECK-LABEL: root fg_LocalReference function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store bind Local(r) [&Global(g_Other)]  ;{{.*}}
// CHECK-NEXT: decl Local(r)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(r)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: store assign %2 [num]  ;{{.*}}
// CHECK-NEXT: ends [Local(r)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
void fg_StaticReference() { static int &r = g_Other; r = 1; }
// CHECK-LABEL: root fg_StaticReference function
// CHECK-NEXT: context 1 static-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: once Global(r) -> B2 B3
// CHECK:  B2
// CHECK-NEXT: store bind Global(r) [&Global(g_Other)]  ;{{.*}}
// CHECK-NEXT: decl kept Global(r)  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: %1 = load Global(r)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: store assign %2 [num]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// A const view removed from a pointer and from a reference: `ptr unconst`.
struct CPlain {
  int b;
  virtual ~CPlain();
};
void fg_UnconstPointer(const CPlain &x) { const_cast<CPlain *>(&x)->b = 4; }
// CHECK-LABEL: root fg_UnconstPointer function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = ptr unconst [&ParamReferent(x)]  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = field %2 b  ;{{.*}}
// CHECK-NEXT: store assign %3 [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
void fg_UnconstReference(const CPlain &x) { const_cast<CPlain &>(x).b = 4; }
// CHECK-LABEL: root fg_UnconstReference function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(x) x  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = ptr unconst [&ParamReferent(x)]  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = field %2 b  ;{{.*}}
// CHECK-NEXT: store assign %3 [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// The dynamic type read by `typeid` and by `dynamic_cast`.
namespace std {
class type_info {
public:
  const char *name() const;
};
} // namespace std
const char *fg_TypeId(CPlain *p) { return typeid(*p).name(); }
// CHECK-LABEL: root fg_TypeId function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = load %2 throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: %4 = call direct std::type_info::name [StaticLiteral(CXXTypeidExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: goto -> B4
void *fg_DynamicCast(CPlain *p) { return dynamic_cast<void *>(p); }
// CHECK-LABEL: root fg_DynamicCast function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = load %2  ;{{.*}}
// CHECK-NEXT: %4 = ptr derived [%1]  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// `a = f()` and built-in `a += f()`: the right operand first.
int &fg_Left();
int fg_Right();
void fg_Assign() { fg_Left() = fg_Right(); }
// CHECK-LABEL: root fg_Assign function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct fg_Right throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: %2 = call direct fg_Left throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: store assign %2 [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B4
void fg_CompoundAssign() { fg_Left() += fg_Right(); }
// CHECK-LABEL: root fg_CompoundAssign function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct fg_Right throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: %2 = call direct fg_Left throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: %3 = load %2  ;{{.*}}
// CHECK-NEXT: %4 = compute [%3, %1]  ;{{.*}}
// CHECK-NEXT: store assign %2 [%4]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// An object argument by a function pointer to a function taking it by
// reference, and by one to an explicit-object member: its address.
struct CExplicit {
  int m;
  void e(this CExplicit &self, int *q);
};
void fg_Reference(CExplicit &, int *);
void fg_ByPointer(int *q, CExplicit x) {
// CHECK-LABEL: root fg_ByPointer function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(q) q  ;{{.*}}
// CHECK-NEXT: decl Local(q)  ;{{.*}}
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: formfn fg_Reference  ;{{.*}}
// CHECK-NEXT: store init Local(pk) [fn fg_Reference]  ;{{.*}}
// CHECK-NEXT: decl Local(pk)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(pk)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(q)  ;{{.*}}
// CHECK-NEXT: call indirect via %1 [&Local(x), %2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(pk)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: ends unwinding [Local(pk)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
  void (*pk)(CExplicit &, int *) = fg_Reference;
  pk(x, q);
}
void fg_ByMember(int *q, CExplicit x) {
// CHECK-LABEL: root fg_ByMember function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(q) q  ;{{.*}}
// CHECK-NEXT: decl Local(q)  ;{{.*}}
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: formfn CExplicit::e  ;{{.*}}
// CHECK-NEXT: store init Local(pe) [fn CExplicit::e]  ;{{.*}}
// CHECK-NEXT: decl Local(pe)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(pe)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(q)  ;{{.*}}
// CHECK-NEXT: call indirect via %1 [&Local(x), %2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(pe)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: ends unwinding [Local(pe)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
  auto pe = &CExplicit::e;
  pe(x, q);
}
// A member pointer through `.*` and `->*`: the base an address and a place
// register, which the solver reads alike.
int fg_DotStar(CValue c, int CValue::*pm) { return c.*pm; }
// CHECK-LABEL: root fg_DotStar function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(c) c  ;{{.*}}
// CHECK-NEXT: decl Local(c)  ;{{.*}}
// CHECK-NEXT: param Local(pm) pm  ;{{.*}}
// CHECK-NEXT: decl Local(pm)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(pm)  ;{{.*}}
// CHECK-NEXT: %2 = field &Local(c) [%1]  ;{{.*}}
// CHECK-NEXT: %3 = load %2  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B2
int fg_ArrowStar(CValue *pc, int CValue::*pm) { return pc->*pm; }
// CHECK-LABEL: root fg_ArrowStar function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(pc) pc  ;{{.*}}
// CHECK-NEXT: decl Local(pc)  ;{{.*}}
// CHECK-NEXT: param Local(pm) pm  ;{{.*}}
// CHECK-NEXT: decl Local(pm)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(pc)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(pm)  ;{{.*}}
// CHECK-NEXT: %3 = deref %1  ;{{.*}}
// CHECK-NEXT: %4 = field %3 [%2]  ;{{.*}}
// CHECK-NEXT: %5 = load %4  ;{{.*}}
// CHECK-NEXT: ret [%5]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// `new (std::nothrow)` and a coroutine's nothrow allocation (in
// flow-lowering-lifetimes.cpp): the argument is the address of
// `std::nothrow`.
using size_t = decltype(sizeof 0);
namespace std {
struct nothrow_t {};
extern const nothrow_t nothrow;
} // namespace std
void *operator new(size_t, const std::nothrow_t &) noexcept;
void operator delete(void *, const std::nothrow_t &) noexcept;
CValue *fg_NewNothrow() { return new (std::nothrow) CValue; }
// CHECK-LABEL: root fg_NewNothrow function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language operator new [num, &Global(nothrow)]  ;{{.*}}
// CHECK-NEXT: construct Heap#1(CXXNewExpr) CValue::CValue  ;{{.*}}
// CHECK-NEXT: decl kept Heap#1(CXXNewExpr)  ;{{.*}}
// CHECK-NEXT: ret [&Heap#1(CXXNewExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B2

