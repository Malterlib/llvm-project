// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The solver (SOLVER.md): what a load gives after each kind of store, and
// strong against weak updates.
int *fg_Give();
struct CPair {
  int *m_pFirst;
  int *m_pSecond;
};
int **g_ppKept;

// A load after each kind of store: an initialization, an assignment, a
// reference bound, pointer arithmetic, a call's result, braces.
void fg_Stores() {
  int a = 0, b = 0;
  int aArray[2] = {0, 0};
  int *pInit = &a;
  int *pAssigned;
  pAssigned = &b;
  int &rBound = a;
  int *pLoaded = pInit;
  int *pFromAssigned = pAssigned;
  int *pThroughBound = &rBound;
  int *pElement = &aArray[0];
  pElement += 1;
  int *pCalled = fg_Give();
  CPair Pair{&a, &b};
  int *pMember = Pair.m_pSecond;
  "flow-point: stores";
// CHECK-LABEL: {{^}}point stores @
// CHECK-NEXT: Local(Pair).Field(m_pFirst) = {Local(a)}
// CHECK-NEXT: Local(Pair).Field(m_pSecond) = {Local(b)}
// CHECK-NEXT: Local(a) = {}
// CHECK-NEXT: Local(aArray).Elem(0) = {}
// CHECK-NEXT: Local(aArray).Elem(1) = {}
// CHECK-NEXT: Local(b) = {}
// CHECK-NEXT: Local(pAssigned) = {Local(b)}
// CHECK-NEXT: Local(pCalled) = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(pElement) = {Local(aArray).Elem(*)}
// CHECK-NEXT: Local(pFromAssigned) = {Local(b)}
// CHECK-NEXT: Local(pInit) = {Local(a)}
// CHECK-NEXT: Local(pLoaded) = {Local(a)}
// CHECK-NEXT: Local(pMember) = {Local(b)}
// CHECK-NEXT: Local(pThroughBound) = {Local(a)}
// CHECK-NEXT: Local(rBound) = {Local(a)}
// CHECK-NOT: {{^  [^ ]}}
}

// A strong update of one place; weak ones of an element at an index that
// can't be told, of a place whose address has left, through a pointer with
// two targets.
void fg_Updates(int _i, bool _b) {
  int a = 0, b = 0, c = 0;
  int *pOne = &a;
  pOne = &b;
  int *aPointers[2] = {&a, &a};
  aPointers[_i] = &b;
  int *pElement = aPointers[0];
  int *pAny = aPointers[_i];
  int *pLeft = &a;
  g_ppKept = &pLeft;
  pLeft = &b;
  int *pX = &a;
  int *pY = &b;
  int **ppEither = _b ? &pX : &pY;
  *ppEither = &c;
  "flow-point: updates";
// CHECK-LABEL: {{^}}point updates @
// CHECK-NEXT: Global(g_ppKept) = {Local(pLeft)}
// CHECK-NEXT: Local(a) = {}
// CHECK-NEXT: Local(aPointers).Elem(*) = {Local(a), Local(b)}
// CHECK-NEXT: Local(aPointers).Elem(0) = {Local(a), Local(b)}
// CHECK-NEXT: Local(aPointers).Elem(1) = {Local(a), Local(b)}
// CHECK-NEXT: Local(b) = {}
// CHECK-NEXT: Local(c) = {}
// CHECK-NEXT: Local(pAny) = {Local(a), Local(b)}
// CHECK-NEXT: Local(pElement) = {Local(a), Local(b)}
// CHECK-NEXT: Local(pLeft) = {Local(a), Local(b)}
// CHECK-NEXT: Local(pOne) = {Local(b)}
// CHECK-NEXT: Local(pX) = {Local(a), Local(c)}
// CHECK-NEXT: Local(pY) = {Local(b), Local(c)}
// CHECK-NEXT: Local(ppEither) = {Local(pX), Local(pY)}
// CHECK-NEXT: escaped: Local(a) Local(b) Local(pLeft)
// CHECK-NOT: {{^  [^ ]}}
}
