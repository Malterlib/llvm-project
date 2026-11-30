// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: cells}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=CELLS
// The fourth review of the solver (U1 to U5), each case with its answer
// under CONTRACTS.md §1.C as amended (Assignment 11). The run-time truth
// harness runs the same shapes (soundness/programs/rs4-*.cpp).
#include "malterlib-concurrency.h"
int g_Static, g_Other;
thread_local int tl_Value;
void fg_Use(const void *);

// U1: a class with `operator*` that is a member of a simple aggregate: no
// trivial handle has a cell, so it is a member like any, and the copy into
// it replaces its member's cell.
struct CH {
  int *m_p;
  int &operator*() const { return *m_p; }
};
struct S {
  CH h;
  int *q;
};
void fg_U1() {
  S s;
  s.h.m_p = &g_Static;
  CH other;
  other.m_p = &tl_Value;
  s.h = other;
  int *r = s.h.m_p;
  "flow-point: u1";
// CHECK-LABEL: {{^}}point u1 @
// CHECK-NEXT: Local(other).Field(m_p) = {ThreadLocal(tl_Value)}
// CHECK-NEXT: Local(r) = {ThreadLocal(tl_Value)}
// CHECK-NEXT: Local(s).Field(h).Field(m_p) = {ThreadLocal(tl_Value)}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(r);
}
void fg_U1b() {
  S s;
  CH other;
  other.m_p = &tl_Value;
  s.h = other;
  s.h.m_p = &g_Static;
  CH c = s.h;
  int *r = c.m_p;
  "flow-point: u1b";
// CHECK-LABEL: {{^}}point u1b @
// CHECK-NEXT: Local(c).Field(m_p) = {Global(g_Static)}
// CHECK-NEXT: Local(other).Field(m_p) = {ThreadLocal(tl_Value)}
// CHECK-NEXT: Local(r) = {Global(g_Static)}
// CHECK-NEXT: Local(s).Field(h).Field(m_p) = {Global(g_Static)}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(r);
}
// Calling its operator takes it (row 8), as any member call.
void fg_U1Call() {
  CH h;
  h.m_p = &g_Static;
  int &v = *h;
  int *r = h.m_p;
  "flow-point: u1-call";
// CHECK-LABEL: {{^}}point u1-call @
// CHECK-NEXT: Local(h).Field(m_p) open = {Global(g_Static), unknown(any)}
// CHECK-NEXT: Local(r) = {Global(g_Static), unknown(any)}
// CHECK-NEXT: Local(v) = {Local(h), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(r);
  fg_Use(&v);
}

// U2: the same at depth K: the handle's members count, so the object is
// nested deeper than K and is memory.
struct L6 { CH h; };
struct L5 { L6 a; };
struct L4 { L5 a; };
struct L3 { L4 a; };
struct L2 { L3 a; };
struct L1 { L2 a; };
void fg_U2() {
  L1 t;
  CH other;
  other.m_p = &g_Static;
  t.a.a.a.a.a.h = other;
  t.a.a.a.a.a.h.m_p = &tl_Value;
  CH c = t.a.a.a.a.a.h;
  int *r = c.m_p;
  "flow-point: u2";
// CHECK-LABEL: {{^}}point u2 @
// CHECK-NEXT: Local(c).Field(m_p) = {Local(t).Field(a).Field(a).Field(a).Field(a).Field(a).Field(h).Any(held), null}
// CHECK-NEXT: Local(other).Field(m_p) = {Global(g_Static)}
// CHECK-NEXT: Local(r) = {Local(t).Field(a).Field(a).Field(a).Field(a).Field(a).Field(h).Any(held), null}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(r);
}

// U3: a glvalue reinterpretation is `ptr bits` of the address (row 10 takes
// the object), as the prvalue form is.
struct SPair {
  int *m_p;
  int *m_q;
};
void fg_U3() {
  SPair s;
  s.m_p = &g_Static;
  s.m_q = &g_Other;
  reinterpret_cast<int *&>(s) = &tl_Value;
  int *q = s.m_q;
  "flow-point: u3";
// CHECK-LABEL: {{^}}point u3 @
// CHECK-NEXT: Local(q) = {Global(g_Other), ThreadLocal(tl_Value), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(s).Field(m_p) open = {Global(g_Static), ThreadLocal(tl_Value), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(s).Field(m_q) open = {Global(g_Other), ThreadLocal(tl_Value), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(q);
}
void fg_U3C() {
  SPair s;
  s.m_p = &g_Static;
  s.m_q = &g_Other;
  (int *&)s = &tl_Value;
  int *q = s.m_q;
  "flow-point: u3-c";
// CHECK-LABEL: {{^}}point u3-c @
// CHECK-NEXT: Local(q) = {Global(g_Other), ThreadLocal(tl_Value), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(s).Field(m_p) open = {Global(g_Static), ThreadLocal(tl_Value), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(s).Field(m_q) open = {Global(g_Other), ThreadLocal(tl_Value), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(q);
}
void fg_U3Prvalue() {
  SPair s;
  s.m_p = &g_Static;
  s.m_q = &g_Other;
  *reinterpret_cast<int **>(&s) = &tl_Value;
  int *q = s.m_q;
  "flow-point: u3-prvalue";
// CHECK-LABEL: {{^}}point u3-prvalue @
// CHECK-NEXT: Local(q) = {Global(g_Other), ThreadLocal(tl_Value), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(s).Field(m_p) open = {Global(g_Static), ThreadLocal(tl_Value), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(s).Field(m_q) open = {Global(g_Other), ThreadLocal(tl_Value), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(q);
}

// U4: row 8 (d) exempts the argument of a `co_return`'s promise call only
// when nothing reachable from the call on any way mentions it again: here a
// destructor the `co_return` runs can throw into a handler that reads x.
int **g_ppKept;
struct CTask {
  struct promise_type {
    CTask get_return_object();
    std::suspend_never initial_suspend() noexcept;
    std::suspend_never final_suspend() noexcept;
    void unhandled_exception();
    void return_value(int *&&_Value) noexcept { g_ppKept = &_Value; }
  };
};
struct CThrowingDestructor {
  ~CThrowingDestructor() noexcept(false);
};
CTask fg_U4Exempt() {
  int *x = &g_Static;
  co_return x;
}
CTask fg_U4DestructorThrows() {
  int *x = &g_Static;
  try {
    CThrowingDestructor d;
    co_return x;
  } catch (...) {
    int *y = x;
    "flow-point: u4-handler";
// CHECK-LABEL: {{^}}point u4-handler @
// CHECK-NEXT: Local(x) open = {Global(g_Static), unknown(any)} stale
// CHECK-NEXT: Local(y) = {Global(g_Static), unknown(any)} stale
// CHECK-NOT: {{^  [^ ]}}
    fg_Use(y);
  }
  co_return nullptr;
}

// U5: the address of a weak variable may be null.
extern int g_Weak __attribute__((weak));
void fg_U5() {
  int *p = &g_Weak;
  if (!p) {
    "flow-point: u5-null";
// CHECK-LABEL: {{^}}point u5-null @
// CHECK-NEXT: Local(p) = {null}
// CHECK-NOT: {{^  [^ ]}}
    return;
  }
  "flow-point: u5-non-null";
// CHECK-LABEL: {{^}}point u5-non-null @
// CHECK-NEXT: Local(p) = {Global(g_Weak)}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(p);
}

// A point that is a label's own statement, or a case's, is printed.
void fg_Label(int n) {
  if (n)
    goto inside;
  return;
inside:
  "flow-point: label-sub";
// CHECK-LABEL: {{^}}point label-sub @
// CHECK-NOT: {{^  [^ ]}}
}
void fg_Case(int n) {
  switch (n) {
  case 1:
    "flow-point: case-sub";
// CHECK-LABEL: {{^}}point case-sub @
// CHECK-NOT: {{^  [^ ]}}
    break;
  }
}

// The pass's decisions.
// CELLS-LABEL: {{^}}cells fg_U1{{$}}
// CELLS-NEXT: {{^}}  Local(s) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(other) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(r) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_U1b{{$}}
// CELLS-NEXT: {{^}}  Local(s) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(other) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(c) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(r) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_U1Call{{$}}
// CELLS-NEXT: {{^}}  Local(h) OPEN by 8 call argument: call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(v) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(r) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_U2{{$}}
// CELLS-NEXT: {{^}}  Local(other) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(c) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(r) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_U3{{$}}
// CELLS-NEXT: {{^}}  Local(s) OPEN by 10 ptr: ptr @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(q) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_U3C{{$}}
// CELLS-NEXT: {{^}}  Local(s) OPEN by 10 ptr: ptr @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(q) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_U3Prvalue{{$}}
// CELLS-NEXT: {{^}}  Local(s) OPEN by 10 ptr: ptr @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(q) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_U4Exempt{{$}}
// CELLS-NEXT: {{^}}  Local(__promise) OPEN by 8 call argument: call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(x) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#4(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_U4DestructorThrows{{$}}
// CELLS-NEXT: {{^}}  Local(__promise) OPEN by 8 call argument: call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(x) OPEN by 8 call argument: call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Temporary#4(MaterializeTemporaryExpr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(y) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#5(MaterializeTemporaryExpr) OPEN by 8 call result object (C2): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_U5{{$}}
// CELLS-NEXT: {{^}}  Local(p) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_Label{{$}}
// CELLS-NEXT: {{^}}  Local(n) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_Case{{$}}
// CELLS-NEXT: {{^}}  Local(n) EXACT{{$}}
