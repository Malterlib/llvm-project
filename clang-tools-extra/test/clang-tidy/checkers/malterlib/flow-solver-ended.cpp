// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The solver (SOLVER.md): a local of one cell, a reference or a pointer, that
// has ended leaves the state: it has no line, and costs the joins after it
// nothing (endedDropped). Not where something could tell it from one that never
// began: a suspension, and two by-value parameters that are given other values.
#include "malterlib-concurrency.h"

using NMib::NConcurrency::TCFuture;
TCFuture<int> fg_Suspend();
void fg_Change(int &_Value);
bool fg_Test();

// A reference and a pointer in a loop: at its start, where the way back comes
// in, and after it neither has a line. A live local without a value has one.
void fg_Loop(int _n) {
  int a = 0, b = 0;
  int *pNone;
  int *pLive = pNone;
  for (int i = 0; i < _n; ++i) {
    "flow-point: loop-start";
// CHECK-LABEL: {{^}}point loop-start @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(i) = {}
// CHECK-NEXT: Local(pLive) = {uninit}
// CHECK-NOT: {{^  [^ ]}}
    int &Reference = fg_Test() ? a : b;
    int *pPointer = &Reference;
    fg_Change(*pPointer);
    "flow-point: loop-end";
// CHECK-LABEL: {{^}}point loop-end @
// CHECK-NEXT: Local(Reference) = {Local(a), Local(b)}
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(i) = {}
// CHECK-NEXT: Local(pLive) = {uninit}
// CHECK-NEXT: Local(pPointer) = {Local(a), Local(b)}
// CHECK-NOT: {{^  [^ ]}}
  }
  "flow-point: loop-after";
// CHECK-LABEL: {{^}}point loop-after @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(pLive) = {uninit}
// CHECK-NOT: {{^  [^ ]}}
}

// The same with one by-value parameter that is given another value.
void fg_OneGiven(int _n, int *_pFirst, int *_pSecond) {
  int a = 0, b = 0;
  for (int i = 0; i < _n; ++i) {
    int &Reference = fg_Test() ? a : b;
    fg_Change(Reference);
    _pFirst = nullptr;
  }
  "flow-point: one-given";
// CHECK-LABEL: {{^}}point one-given @
// CHECK-NEXT: Local(_pFirst) = {Local(_pFirst).Deref, null}
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}

// With two of them: a join asks for the first value of each, in the order of
// the map, so what has ended stays.
void fg_TwoGiven(int _n, int *_pFirst, int *_pSecond) {
  int a = 0, b = 0;
  for (int i = 0; i < _n; ++i) {
    int &Reference = fg_Test() ? a : b;
    fg_Change(Reference);
    _pFirst = nullptr;
    _pSecond = nullptr;
  }
  "flow-point: two-given";
// CHECK-LABEL: {{^}}point two-given @
// CHECK-NEXT: Local(Reference) = {uninit}
// CHECK-NEXT: Local(_pFirst) = {Local(_pFirst).Deref, null}
// CHECK-NEXT: Local(_pSecond) = {Local(_pSecond).Deref, null}
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(i) = {uninit}
// CHECK-NOT: {{^  [^ ]}}
}

// With a suspension, which makes stale what has an entry, so what has ended
// stays.
TCFuture<int> fg_Suspended(int _n) {
  int a = 0, b = 0;
  for (int i = 0; i < _n; ++i) {
    int &Reference = fg_Test() ? a : b;
    fg_Change(Reference);
  }
  "flow-point: before-suspension";
// CHECK-LABEL: {{^}}point before-suspension @
// CHECK-NEXT: Local(Reference) = {uninit}
// CHECK-NEXT: Local(__promise).Field(m_pPromiseData) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(_n') = {} stale
// CHECK-NEXT: Local(_n) = {uninit} stale
// CHECK-NEXT: Local(a) open = {unknown(any)} stale
// CHECK-NEXT: Local(b) open = {unknown(any)} stale
// CHECK-NEXT: Local(i) = {uninit}
// CHECK-NOT: {{^  [^ ]}}
  co_await fg_Suspend();
  "flow-point: after-suspension";
// CHECK-LABEL: {{^}}point after-suspension @
// CHECK-NEXT: Local(Reference) = {uninit} stale
// CHECK-NEXT: Local(__promise).Field(m_pPromiseData) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(_n') = {} stale
// CHECK-NEXT: Local(_n) = {uninit} stale
// CHECK-NEXT: Local(a) open = {unknown(any)} stale
// CHECK-NEXT: Local(b) open = {unknown(any)} stale
// CHECK-NEXT: Local(i) = {uninit} stale
// CHECK-NOT: {{^  [^ ]}}
  co_return a;
}
