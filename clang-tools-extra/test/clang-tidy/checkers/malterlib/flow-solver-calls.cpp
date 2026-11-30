// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The solver (SOLVER.md): calls through function values, what leaves, a
// default's result applied at each use.
void fg_Read(int const *_p);
void fg_Change(int *_p);
void fg_Other(int *_p);
int *fg_Keep(int *_p);
int **g_ppGlobal;
int *g_pGlobal;

// A call through a local function pointer with one target, with two, and
// with one that can't be told.
void fg_Through(bool _b, void (*_pUnknown)(int *)) {
  int a = 0, b = 0, c = 0;
  int *pA = &a, *pB = &b, *pC = &c;
  void (*pOne)(int *) = &fg_Change;
  pOne(pA);
  "flow-point: one-target";
// CHECK-LABEL: {{^}}point one-target @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(pA) = {Local(a)}
// CHECK-NEXT: Local(pB) = {Local(b)}
// CHECK-NEXT: Local(pC) = {Local(c)}
// CHECK-NEXT: Local(pOne) = {fn fg_Change}
// CHECK-NOT: {{^  [^ ]}}
  void (*pTwo)(int *) = _b ? &fg_Change : &fg_Other;
  pTwo(pB);
  "flow-point: two-targets";
// CHECK-LABEL: {{^}}point two-targets @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(pA) = {Local(a)}
// CHECK-NEXT: Local(pB) = {Local(b)}
// CHECK-NEXT: Local(pC) = {Local(c)}
// CHECK-NEXT: Local(pOne) = {fn fg_Change}
// CHECK-NEXT: Local(pTwo) = {fn fg_Change, fn fg_Other}
// CHECK-NOT: {{^  [^ ]}}
  void (*pChecked)(int *) = _b ? &fg_Change : (void (*)(int *))nullptr;
  if (pChecked)
    pChecked(pB);
  "flow-point: checked-target";
// CHECK-LABEL: {{^}}point checked-target @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(pA) = {Local(a)}
// CHECK-NEXT: Local(pB) = {Local(b)}
// CHECK-NEXT: Local(pC) = {Local(c)}
// CHECK-NEXT: Local(pChecked) = {fn fg_Change, null}
// CHECK-NEXT: Local(pOne) = {fn fg_Change}
// CHECK-NEXT: Local(pTwo) = {fn fg_Change, fn fg_Other}
// CHECK-NOT: {{^  [^ ]}}
  _pUnknown(pC);
  "flow-point: unknown-target";
// CHECK-LABEL: {{^}}point unknown-target @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(pA) = {Local(a)}
// CHECK-NEXT: Local(pB) = {Local(b)}
// CHECK-NEXT: Local(pC) = {Local(c)}
// CHECK-NEXT: Local(pChecked) = {fn fg_Change, null}
// CHECK-NEXT: Local(pOne) = {fn fg_Change}
// CHECK-NEXT: Local(pTwo) = {fn fg_Change, fn fg_Other}
// CHECK-NOT: {{^  [^ ]}}
}

// What takes a local (OPEN): given to a call that can't be told, stored in a global,
// thrown; returned (the exit).
int *fg_Leave(void (*_pUnknown)(int **)) {
  int a = 0, b = 0, c = 0, d = 0;
  int *pA = &a;
  _pUnknown(&pA);
  g_pGlobal = &b;
  try {
    throw &c;
  } catch (int *pCaught) {
    "flow-point: caught";
// CHECK-LABEL: {{^}}point caught @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(d) open = {unknown(any)}
// CHECK-NEXT: Local(pA) open = {Local(a), unknown(any)}
// CHECK-NEXT: Local(pCaught) = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
// CHECK-LABEL: {{^}}exit{{$}}
// CHECK-NEXT: Local(_pUnknown) = {uninit}
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(d) open = {unknown(any)}
// CHECK-NEXT: Local(pA) open = {Local(a), unknown(any)}
// CHECK-NEXT: Local(pCaught) = {uninit}
// CHECK-NOT: {{^  [^ ]}}
  }
  "flow-point: exit";
  return &d;
}

// A default argument's result and a default member initializer's, applied
// at two uses each: what the default reads is what the caller holds there.
int g_A, g_B;
int *g_pCurrent;
int *fg_Default(int *_p = g_pCurrent);
struct CDefaults {
  int *m_pFirst = g_pCurrent;
  int *m_pSecond = m_pFirst;
};
void fg_Defaults() {
  g_pCurrent = &g_A;
  int *pFirstUse = fg_Default();
  CDefaults First{};
  g_pCurrent = &g_B;
  int *pSecondUse = fg_Default();
  CDefaults Second{};
  "flow-point: defaults";
// CHECK-LABEL: {{^}}point defaults @
// CHECK-NEXT: Local(First).Field(m_pFirst) open = {Global(g_pCurrent).Deref, null, unknown(any)}
// CHECK-NEXT: Local(First).Field(m_pSecond) open = {Global(g_pCurrent).Deref, null, unknown(any)}
// CHECK-NEXT: Local(Second).Field(m_pFirst) open = {Global(g_pCurrent).Deref, null, unknown(any)}
// CHECK-NEXT: Local(Second).Field(m_pSecond) open = {Global(g_pCurrent).Deref, null, unknown(any)}
// CHECK-NEXT: Local(pFirstUse) = {Global(g_pCurrent).Deref, null, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(pSecondUse) = {Global(g_pCurrent).Deref, null, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
}
