// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// The fifth review of the solver (U1, S1, the harness's same-named locals),
// each case with its answer under CONTRACTS.md §1.C as amended (Assignment
// 14). The run-time truth harness runs the same shapes
// (soundness/programs/rs5-*.cpp).
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency;
int g_Static, g_Other;
thread_local int tl_Value;
void fg_Use(const void *);
int fg_C(int);
int *fg_Id(int *);

// U1: a place register of more than N places isn't cut to `unknown`: the
// store through it reaches every cell it may name.
void fg_Cap() {
  int *x0 = &g_Static;
  int *x1 = &g_Static;
  int *x2 = &g_Static;
  int *x3 = &g_Static;
  int *x4 = &g_Static;
  int *x5 = &g_Static;
  int *x6 = &g_Static;
  int *x7 = &g_Static;
  int *x8 = &g_Static;
  int *x9 = &g_Static;
  int *x10 = &g_Static;
  int *x11 = &g_Static;
  int *x12 = &g_Static;
  int *x13 = &g_Static;
  int *x14 = &g_Static;
  int *x15 = &g_Static;
  int *x16 = &g_Static;
  int *x17 = &g_Static;
  int *x18 = &g_Static;
  int *x19 = &g_Static;
  int *x20 = &g_Static;
  int *x21 = &g_Static;
  int *x22 = &g_Static;
  int *x23 = &g_Static;
  int *x24 = &g_Static;
  int *x25 = &g_Static;
  int *x26 = &g_Static;
  int *x27 = &g_Static;
  int *x28 = &g_Static;
  int *x29 = &g_Static;
  int *x30 = &g_Static;
  int *x31 = &g_Static;
  int *x32 = &g_Static;
  int *x33 = &g_Static;
  int *x34 = &g_Static;
  int *x35 = &g_Static;
  int *x36 = &g_Static;
  int *x37 = &g_Static;
  int *x38 = &g_Static;
  int *x39 = &g_Static;
  int *x40 = &g_Static;
  int *x41 = &g_Static;
  int *x42 = &g_Static;
  int *x43 = &g_Static;
  int *x44 = &g_Static;
  int *x45 = &g_Static;
  int *x46 = &g_Static;
  int *x47 = &g_Static;
  int *x48 = &g_Static;
  int *x49 = &g_Static;
  int *x50 = &g_Static;
  int *x51 = &g_Static;
  int *x52 = &g_Static;
  int *x53 = &g_Static;
  int *x54 = &g_Static;
  int *x55 = &g_Static;
  int *x56 = &g_Static;
  int *x57 = &g_Static;
  int *x58 = &g_Static;
  int *x59 = &g_Static;
  int *x60 = &g_Static;
  int *x61 = &g_Static;
  int *x62 = &g_Static;
  int *x63 = &g_Static;
  int *x64 = &g_Static;
  int *x65 = &g_Static;
  (fg_C(0) ? x0 : (fg_C(1) ? x1 : (fg_C(2) ? x2 : (fg_C(3) ? x3 : (fg_C(4) ? x4 : (fg_C(5) ? x5 : (fg_C(6) ? x6 : (fg_C(7) ? x7 : (fg_C(8) ? x8 : (fg_C(9) ? x9 : (fg_C(10) ? x10 : (fg_C(11) ? x11 : (fg_C(12) ? x12 : (fg_C(13) ? x13 : (fg_C(14) ? x14 : (fg_C(15) ? x15 : (fg_C(16) ? x16 : (fg_C(17) ? x17 : (fg_C(18) ? x18 : (fg_C(19) ? x19 : (fg_C(20) ? x20 : (fg_C(21) ? x21 : (fg_C(22) ? x22 : (fg_C(23) ? x23 : (fg_C(24) ? x24 : (fg_C(25) ? x25 : (fg_C(26) ? x26 : (fg_C(27) ? x27 : (fg_C(28) ? x28 : (fg_C(29) ? x29 : (fg_C(30) ? x30 : (fg_C(31) ? x31 : (fg_C(32) ? x32 : (fg_C(33) ? x33 : (fg_C(34) ? x34 : (fg_C(35) ? x35 : (fg_C(36) ? x36 : (fg_C(37) ? x37 : (fg_C(38) ? x38 : (fg_C(39) ? x39 : (fg_C(40) ? x40 : (fg_C(41) ? x41 : (fg_C(42) ? x42 : (fg_C(43) ? x43 : (fg_C(44) ? x44 : (fg_C(45) ? x45 : (fg_C(46) ? x46 : (fg_C(47) ? x47 : (fg_C(48) ? x48 : (fg_C(49) ? x49 : (fg_C(50) ? x50 : (fg_C(51) ? x51 : (fg_C(52) ? x52 : (fg_C(53) ? x53 : (fg_C(54) ? x54 : (fg_C(55) ? x55 : (fg_C(56) ? x56 : (fg_C(57) ? x57 : (fg_C(58) ? x58 : (fg_C(59) ? x59 : (fg_C(60) ? x60 : (fg_C(61) ? x61 : (fg_C(62) ? x62 : (fg_C(63) ? x63 : (fg_C(64) ? x64 : x65))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))) = &g_Other;
  "flow-point: cap";
// CHECK-LABEL: {{^}}point cap @
// CHECK: Local(x1) = {Global(g_Other), Global(g_Static)}
// CHECK: Local(x65) = {Global(g_Other), Global(g_Static)}
  fg_Use(x0);
}

// A store whose destination can't be told is a store into memory: it joins
// into every OPEN cell of the type stored (the OPEN `p` holds `tl_Value`, the
// OPEN `n` of another type doesn't).
int **fg_Get();
void fg_UnknownDestination() {
  int *p = &g_Static;
  long *n = nullptr;
  fg_Use(&p);
  fg_Use(&n);
  *fg_Get() = &tl_Value;
  "flow-point: unknown-destination";
// CHECK-LABEL: {{^}}point unknown-destination @
// CHECK-NEXT: Local(n) open = {null, unknown(any)}
// CHECK-NEXT: Local(p) open = {Global(g_Static), ThreadLocal(tl_Value), unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}

// S1: a call result that may refer to a Stale argument is Stale; one made
// from a number isn't.
TCFuture<int> fg_Work();
TCFuture<int> fg_Stale(int _c) {
  int *p = _c ? &g_Static : &g_Other;
  int Key = _c;
  co_await fg_Work();
  int *q = fg_Id(p);
  int *r = fg_Id(nullptr);
  int *s = p + 1;
  (void)Key;
  "flow-point: stale";
// CHECK-LABEL: {{^}}point stale @
// CHECK: Local(p) = {Global(g_Other), Global(g_Static)} stale
// CHECK-NEXT: Local(q) = {Global(g_Other), Global(g_Static), unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(r) = {null, unknown@{{[0-9]+:[0-9]+}}}{{$}}
// CHECK-NEXT: Local(s) = {Global(g_Other).Any(held), Global(g_Static).Any(held)} stale
  fg_Use(q);
  fg_Use(r);
  fg_Use(s);
  co_return 0;
}

// A trusted handle's step on a Stale handle is Stale (§1.C.1 "Stale"); what
// `*It` refers to is loaded from memory after the suspension: fresh (the
// rules count the `*` on a Stale handle as a use of it, §2.11).
template <class T> struct TCVectorIterator {
  TCVectorIterator(const TCVectorIterator &);
  TCVectorIterator &operator=(const TCVectorIterator &);
  T &operator*() const;
  TCVectorIterator &operator++();
  bool operator!=(const TCVectorIterator &) const;
};
template <class T> struct TCVector {
  TCVectorIterator<T> begin();
  TCVectorIterator<T> end();
};
TCFuture<int> fg_StaleStep(TCVector<int *> &_Vector) {
  auto It = _Vector.begin();
  co_await fg_Work();
  ++It;
  int *p = *It;
  "flow-point: stale-step";
// CHECK-LABEL: {{^}}point stale-step @
// CHECK: Local(It) = {ParamReferent(_Vector), null, unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK: Local(p) = {ParamReferent(_Vector).Deref, unknown@{{[0-9]+:[0-9]+}}}{{$}}
  fg_Use(p);
  co_return 0;
}

// Two locals of one name are told apart by where each is declared; an array
// of more than 8 elements has its any-element cell.
void fg_Shadow(int _c) {
  int *x = &g_Static;
  int *a[10];
  a[9] = &g_Other;
  a[_c] = &g_Static;
  {
    int *x = &g_Other;
    "flow-point: shadow";
// CHECK-LABEL: {{^}}point shadow @
// CHECK: Local(a).Elem(*) = {Global(g_Other), Global(g_Static), uninit}
// CHECK: Local(x@{{[0-9]+}}:8) = {Global(g_Static)}
// CHECK-NEXT: Local(x@{{[0-9]+}}:10) = {Global(g_Other)}
    fg_Use(x);
  }
  fg_Use(x);
}
