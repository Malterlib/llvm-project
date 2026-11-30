// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The solver (SOLVER.md): the joins where paths meet, at an if, a loop, a
// switch, a goto, a handler; a local before it has its value and after its
// scope.
void fg_Throws();
int fg_Number();

// The join after an if.
void fg_If(bool _b) {
  int a = 0, b = 0;
  int *p = &a;
  if (_b)
    p = &b;
  "flow-point: if";
// CHECK-LABEL: {{^}}point if @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(a), Local(b)}
// CHECK-NOT: {{^  [^ ]}}
}

// A loop whose values take more than one pass to settle.
void fg_Loop(int _n) {
  int a = 0, b = 0, c = 0;
  int *p = &a, *q = &b, *r = &c;
  for (int i = 0; i < _n; ++i) {
    r = q;
    q = p;
  }
  "flow-point: loop";
// CHECK-LABEL: {{^}}point loop @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(i) = {uninit}
// CHECK-NEXT: Local(p) = {Local(a)}
// CHECK-NEXT: Local(q) = {Local(a), Local(b)}
// CHECK-NEXT: Local(r) = {Local(a), Local(b), Local(c)}
// CHECK-NOT: {{^  [^ ]}}
}

// A switch whose case falls through to the next.
void fg_Switch(int _n) {
  int a = 0, b = 0, c = 0;
  int *p = &a, *q = nullptr;
  switch (_n) {
  case 0:
    p = &b;
    [[fallthrough]];
  case 1:
    q = p;
    break;
  default:
    q = &c;
    break;
  }
  "flow-point: switch";
// CHECK-LABEL: {{^}}point switch @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(a), Local(b)}
// CHECK-NEXT: Local(q) = {Local(a), Local(b), Local(c)}
// CHECK-NOT: {{^  [^ ]}}
}

// A goto past the place where a local is given its value.
void fg_Goto(bool _b) {
  int a = 0;
  if (_b)
    goto Skip;
  {
    int *p;
    p = &a;
  Skip:
    int *q = p;
    "flow-point: goto";
// CHECK-LABEL: {{^}}point goto @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(a), uninit}
// CHECK-NEXT: Local(q) = {Local(a), uninit}
// CHECK-NOT: {{^  [^ ]}}
  }
}

// A handler: what the try block did before each call that can throw.
void fg_Try() {
  int a = 0, b = 0, c = 0;
  int *p = &a;
  try {
    fg_Throws();
    p = &b;
    fg_Throws();
    p = &c;
  } catch (...) {
    int *q = p;
    "flow-point: catch";
// CHECK-LABEL: {{^}}point catch @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(a), Local(b)}
// CHECK-NEXT: Local(q) = {Local(a), Local(b)}
// CHECK-NOT: {{^  [^ ]}}
  }
  "flow-point: after-try";
// CHECK-LABEL: {{^}}point after-try @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(a), Local(b), Local(c)}
// CHECK-NEXT: Local(q) = {uninit}
// CHECK-NOT: {{^  [^ ]}}
}

// A local read before it has its value, and after its scope ended.
void fg_Lifetimes() {
  int *pNone;
  int *pRead = pNone;
  int **ppEnded;
  {
    int a = 0;
    int *pInner = &a;
    ppEnded = &pInner;
  }
  int *pAfter = *ppEnded;
  "flow-point: lifetimes";
// CHECK-LABEL: {{^}}point lifetimes @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(pAfter) = {Local(a), unknown(any)}
// CHECK-NEXT: Local(pInner) open = {Local(a), unknown(any)}
// CHECK-NEXT: Local(pRead) = {uninit}
// CHECK-NEXT: Local(ppEnded) = {Local(pInner)}
// CHECK-NOT: {{^  [^ ]}}
}
