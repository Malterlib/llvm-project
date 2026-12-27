// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The solver (SOLVER.md): the states share what their cells hold until one of
// them changes it (CHeldValue, CHeldCells): a store on one way, in a loop, before
// a throwing call or in a handler leaves the states of the others as they were.
int fg_Number();
bool fg_Test();
void fg_Throws(int *_pValue);

// Of a branch: each way has its own, and both after it.
void fg_Ways() {
  int a = 0, b = 0, c = 0;
  int *p = &a, *q = &b;
  if (fg_Test()) {
    p = &c;
    "flow-point: one-way";
// CHECK-LABEL: {{^}}point one-way @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(c)}
// CHECK-NEXT: Local(q) = {Local(b)}
// CHECK-NOT: {{^  [^ ]}}
  } else {
    "flow-point: other-way";
// CHECK-LABEL: {{^}}point other-way @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(a)}
// CHECK-NEXT: Local(q) = {Local(b)}
// CHECK-NOT: {{^  [^ ]}}
    q = p;
  }
  "flow-point: ways-after";
// CHECK-LABEL: {{^}}point ways-after @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(a), Local(c)}
// CHECK-NEXT: Local(q) = {Local(a), Local(b)}
// CHECK-NOT: {{^  [^ ]}}
}

// Of a switch: the way past every case has what was before it.
void fg_Cases() {
  int a = 0, b = 0;
  int *p = &a, *q = nullptr;
  switch (fg_Number()) {
  case 0:
    p = &b;
    break;
  case 1:
    "flow-point: case";
// CHECK-LABEL: {{^}}point case @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(a)}
// CHECK-NEXT: Local(q) = {null}
// CHECK-NOT: {{^  [^ ]}}
    q = p;
    break;
  }
  "flow-point: cases-after";
// CHECK-LABEL: {{^}}point cases-after @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(a), Local(b)}
// CHECK-NEXT: Local(q) = {Local(a), null}
// CHECK-NOT: {{^  [^ ]}}
}

// Of an exception: thrown before the store after the call, not after it.
void fg_Thrown() {
  int a = 0, b = 0, c = 0;
  int *p = &a;
  try {
    p = &b;
    fg_Throws(p);
    p = &c;
    "flow-point: not-thrown";
// CHECK-LABEL: {{^}}point not-thrown @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(c)}
// CHECK-NOT: {{^  [^ ]}}
  } catch (...) {
    "flow-point: thrown";
// CHECK-LABEL: {{^}}point thrown @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(b)}
// CHECK-NOT: {{^  [^ ]}}
  }
}

// Round a loop: each pointer gets what the next held the time before, all three
// after three times.
void fg_Round() {
  int a = 0, b = 0, c = 0;
  int *p = &a, *q = &b, *r = &c;
  while (fg_Test()) {
    if (fg_Test())
      p = q;
    if (fg_Test())
      q = r;
    if (fg_Test())
      r = p;
  }
  "flow-point: round";
// CHECK-LABEL: {{^}}point round @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(c) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(a), Local(b), Local(c)}
// CHECK-NEXT: Local(q) = {Local(a), Local(b), Local(c)}
// CHECK-NEXT: Local(r) = {Local(a), Local(b), Local(c)}
// CHECK-NOT: {{^  [^ ]}}
}
