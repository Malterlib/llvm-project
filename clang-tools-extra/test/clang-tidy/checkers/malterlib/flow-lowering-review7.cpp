// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs | FileCheck %s

// The seventh review of the lowering, #2, #4, #6, #8: ONE function decides where an exception goes, for every source
// of one (a throwing instruction, a try's dispatch when no handler matches, a default's use, a coroutine's ramp), with
// the noexcept boundaries of the root, of in-place lambdas and of a coroutine's ramp.
#include "malterlib-concurrency.h"
void use(int);
int g();
// #2: an exception no handler of the `try` matches leaves the noexcept function: terminate.
void n3() noexcept { try { use(1); } catch (int) { use(2); } }
// #2: ... or the noexcept in-place lambda, before the outer catch (...).
void n4() { try { [&]() noexcept { try { use(1); } catch (int) {} }(); } catch (...) { use(3); } }
// #4: a default whose root terminates doesn't throw at its use.
struct S { int x = []() noexcept { return g(); }(); };
void n7() { try { S s{}; use(s.x); } catch (...) { use(3); } }
void dflt(int a = []() noexcept { return g(); }());
void n8() { try { dflt(); } catch (...) { use(4); } }
// #6: a call through a pointer to a noexcept member function can't throw.
struct C { void m() noexcept; };
void n9(void (C::*mp)() noexcept, C &c) { (c.*mp)(); }
// #8: what a noexcept coroutine's ramp throws terminates.
NMib::NConcurrency::TCFuture<int> c3() noexcept { co_return 0; }
// CHECK-LABEL: root n3 function
// CHECK: dispatch -> B3 !B5
// CHECK: {{^}} B5{{$}}
// CHECK-NEXT: terminate
// CHECK-LABEL: root n4 function
// CHECK: dispatch -> B4 !B6
// CHECK: {{^}} B6{{$}}
// CHECK-NEXT: terminate
// CHECK-LABEL: root n7 function
// CHECK: default x [&Local(s)] ;{{.*}}
// CHECK-LABEL: root n8 function
// CHECK: %1 = default a ;{{.*}}
// CHECK-LABEL: root n9 function
// CHECK: call indirect via %1 [ParamReferent(c)] ;{{.*}}
// CHECK-LABEL: root c3 function
// CHECK: call direct operator new [%1] throws ;{{.*}}
// CHECK-NEXT: goto -> B2 !B20
// CHECK: {{^}} B20{{$}}
// CHECK-NEXT: terminate
// CHECK-NOT: !B22
// CHECK: B22 unwind-exit
// #7: an access of a namespace-scope or class-static thread_local with a dynamic initializer runs it once per thread:
// the static local's `once` splice, with its exceptional way; not one with constant initialization.
struct G { int *p; G(); };
G mk();
void useG(G *);
thread_local G tg = mk();
struct SG { static thread_local G ms_t; };
thread_local G SG::ms_t = mk();
thread_local int tc = 5;
void f4() { useG(&tg); }
void f5() { try { useG(&SG::ms_t); } catch (...) {} }
int f6() { return tc; }
// CHECK-LABEL: root f4 function
// CHECK: once ThreadLocal(tg) -> B2 B3
// CHECK-NEXT: {{^}} B2{{$}}
// CHECK-NEXT: call direct mk -> ThreadLocal(tg) throws ; {{.*}} ctx 1
// CHECK-LABEL: root f5 function
// CHECK: once ThreadLocal(ms_t) -> B2 B3
// CHECK-NEXT: {{^}} B2{{$}}
// CHECK-NEXT: call direct mk -> ThreadLocal(ms_t) throws ; {{.*}} ctx 1
// CHECK: dispatch
// CHECK-LABEL: root f6 function
// CHECK-NOT: once
// CHECK: ret
