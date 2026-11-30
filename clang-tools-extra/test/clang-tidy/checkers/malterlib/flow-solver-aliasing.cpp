// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// Aliasing shapes: two names that may be one object. Each must give "not
// known" (what the declaration says: a `Held` place, `unknown`), never a
// definite content that can be wrong (CONTRACTS.md §1.C: a local whose address
// is taken is OPEN).
#include "malterlib-concurrency.h"

using NMib::NConcurrency::TCFuture;
TCFuture<int> fg_Work();
int g_A, g_B;
int *g_p;
int **g_pp;
void fg_Call();
void fg_Take(int **);

// Two parameters that may be the same object (`fg_Two(p, p)`).
void fg_Two(int *&a, int *&b, int *x, int *y) {
  a = x;
  b = y;
  int *r = a;
  "flow-point: two-parameters";
// CHECK-LABEL: {{^}}point two-parameters @
// CHECK-NEXT: Local(r) = {ParamReferent(a).Deref, null}
// CHECK-NOT: {{^  [^ ]}}
}

// `this` and a parameter that may be `*this`.
struct CSelf {
  int *m_p;
  void f_Other(CSelf &o, int *x, int *y);
};
void CSelf::f_Other(CSelf &o, int *x, int *y) {
  m_p = x;
  o.m_p = y;
  int *r = m_p;
  "flow-point: this-and-parameter";
// CHECK-LABEL: {{^}}point this-and-parameter @
// CHECK-NEXT: Local(r) = {This.Field(m_p).Deref, null}
// CHECK-NOT: {{^  [^ ]}}
}

// A pointer stored in memory and read back.
void fg_StoredAndRead(int *x) {
  int *pLocal = x;
  g_pp = &pLocal;
  *g_pp = nullptr;
  int *r = pLocal;
  int **q = g_pp;
  "flow-point: stored-and-read";
// CHECK-LABEL: {{^}}point stored-and-read @
// CHECK-NEXT: Local(pLocal) open = {Local(x).Deref, null, unknown(any)}
// CHECK-NEXT: Local(q) = {Global(g_pp).Deref, null}
// CHECK-NEXT: Local(r) = {Local(x).Deref, null, unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}

// A local whose address went to a callee, read after another call.
void fg_AddressGiven(int *x) {
  int *pLocal = x;
  fg_Take(&pLocal);
  fg_Call();
  int *r = pLocal;
  "flow-point: address-given";
// CHECK-LABEL: {{^}}point address-given @
// CHECK-NEXT: Local(pLocal) open = {Local(x).Deref, null, unknown(any)}
// CHECK-NEXT: Local(r) = {Local(x).Deref, null, unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}

// A closure that leaves, called.
void fg_Closure(int *x) {
  int *pLocal = nullptr;
  auto fSet = [&pLocal, x] { pLocal = x; };
  fSet();
  int *r = pLocal;
  "flow-point: closure";
// CHECK-LABEL: {{^}}point closure @
// CHECK-NEXT: Local(fSet).Field(pLocal) open = {Local(pLocal), unknown(any)}
// CHECK-NEXT: Local(fSet).Field(x) open = {Local(x).Deref, null, unknown(any)}
// CHECK-NEXT: Local(pLocal) open = {null, unknown(any)}
// CHECK-NEXT: Local(r) = {null, unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}

// A global written between two reads.
void fg_Global(int *&_r) {
  g_p = &g_A;
  int *r1 = g_p;
  _r = &g_B;
  int *r2 = g_p;
  "flow-point: global";
// CHECK-LABEL: {{^}}point global @
// CHECK-NEXT: Local(r1) = {Global(g_p).Deref, null}
// CHECK-NEXT: Local(r2) = {Global(g_p).Deref, null}
// CHECK-NOT: {{^  [^ ]}}
}

// A suspension between two reads of a member.
struct CActorLike {
  int *m_p;
  TCFuture<int> f_Run();
};
TCFuture<int> CActorLike::f_Run() {
  m_p = &g_A;
  int *r1 = m_p;
  co_await fg_Work();
  int *r2 = m_p;
  "flow-point: suspension";
// CHECK-LABEL: {{^}}point suspension @
// CHECK-NEXT: Local(__promise).Field(m_pPromiseData) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(r1) = {This.Field(m_p).Deref, null} stale
// CHECK-NEXT: Local(r2) = {This.Field(m_p).Deref, null}
// CHECK-NOT: {{^  [^ ]}}
  co_return 0;
}
