// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The solver (SOLVER.md): stale values after each suspension, a by-value
// parameter's frame copy, the paths where the coroutine is destroyed while
// suspended.
#include "malterlib-concurrency.h"

using NMib::NConcurrency::TCFuture;
TCFuture<int> fg_Work();
struct CObject {
  CObject();
  CObject(CObject &&);
  ~CObject();
  int *m_pValue;
};
int g_A, g_B, g_C;
int *g_pState;

// Every value is stale after a suspension, until loaded again from where it
// isn't the frame's; a by-value parameter is its frame copy; the paths where
// the coroutine is destroyed while suspended go to its end too.
TCFuture<int> fg_Stale(CObject _Object, int *_pGiven) {
  int a = 0;
  int *p = &a;
  g_pState = &g_A;
  co_await fg_Work();
  "flow-point: after-first";
// CHECK-LABEL: {{^}}point after-first @
// CHECK-NEXT: Global(g_pState) = {Global(g_A)} stale
// CHECK-NEXT: Local(_Object') = {Local(_Object), unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(_Object) = {Local(_Object).Deref, unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(__promise) = {unknown@{{[0-9]+:[0-9]+}}, unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(_pGiven') = {Local(_pGiven).Deref} stale
// CHECK-NEXT: Local(a) = {} stale
// CHECK-NEXT: Local(p) = {Local(a)} stale
// CHECK-NEXT: ReturnSlot = {Local(__promise), unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: escaped: Global(g_A) Local(__promise)
// CHECK-NOT: {{^  [^ ]}}
  int *q = p;
  int *pMember = _Object.m_pValue;
  g_pState = &g_B;
  co_await fg_Work();
  "flow-point: after-second";
// CHECK-LABEL: {{^}}point after-second @
// CHECK-NEXT: Global(g_pState) = {Global(g_B)} stale
// CHECK-NEXT: Local(_Object') = {Local(_Object), unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(_Object) = {Local(_Object).Deref, unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(__promise) = {unknown@{{[0-9]+:[0-9]+}}, unknown@{{[0-9]+:[0-9]+}}, unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(_pGiven') = {Local(_pGiven).Deref} stale
// CHECK-NEXT: Local(a) = {} stale
// CHECK-NEXT: Local(p) = {Local(a)} stale
// CHECK-NEXT: Local(pMember) = {Local(_Object), unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(q) = {Local(a)} stale
// CHECK-NEXT: ReturnSlot = {Local(__promise), unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: escaped: Global(g_A) Global(g_B) Local(__promise)
// CHECK-NOT: {{^  [^ ]}}
// CHECK-LABEL: {{^}}exit{{$}}
// CHECK-NEXT: Global(g_pState) = {Global(g_A), Global(g_B), Global(g_C), Global(g_pState).Deref} stale
// CHECK-NEXT: Local(_Object') = {uninit}
// CHECK-NEXT: Local(_Object) = {uninit}
// CHECK-NEXT: Local(__promise) = {uninit}
// CHECK-NEXT: Local(_pGiven') = {uninit}
// CHECK-NEXT: Local(_pGiven) = {uninit}
// CHECK-NEXT: Local(_pGiven).Deref = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(a) = {uninit} stale
// CHECK-NEXT: Local(p) = {uninit} stale
// CHECK-NEXT: Local(pMember) = {uninit} stale
// CHECK-NEXT: Local(q) = {uninit} stale
// CHECK-NEXT: ReturnSlot = {Local(__promise), unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: escaped: Global(g_A) Global(g_B) Global(g_C) Local(__promise)
// CHECK-NOT: {{^  [^ ]}}
  g_pState = &g_C;
  "flow-point: exit";
  co_return *_pGiven;
}
