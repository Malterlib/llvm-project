// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The solver (SOLVER.md): a lambda called where it is written and one that
// leaves.
void fg_Keep(void *);
template <typename t_CFunctor> void fg_Store(t_CFunctor &&_Functor) { fg_Keep(&_Functor); }

// A lambda called where it is written: reading and writing what it
// captures by reference, and by copy.
void fg_InPlace() {
  int a = 0, b = 0;
  int *p = &a;
  int *q = &a;
  [&p, q, &b]() mutable {
    "flow-point: inside";
// CHECK-LABEL: {{^}}point inside @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(a)}
// CHECK-NEXT: Local(q) = {Local(a)}
// CHECK-NOT: {{^  [^ ]}}
    p = &b;
    q = &b;
    "flow-point: inside-after";
// CHECK-LABEL: {{^}}point inside-after @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(b)}
// CHECK-NEXT: Local(q) = {Local(a)}
// CHECK-NOT: {{^  [^ ]}}
  }();
  "flow-point: after-call";
// CHECK-LABEL: {{^}}point after-call @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(b) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(b)}
// CHECK-NEXT: Local(q) = {Local(a)}
// CHECK-NOT: {{^  [^ ]}}
}

// A closure that leaves: what it captures by reference is taken (OPEN); in its own root
// what it captures is what it was given.
void fg_Leaves() {
  int a = 0;
  int *p = &a;
  fg_Store([&a, p] {
    int *q = p;
    "flow-point: leaving-body";
  });
  "flow-point: after-leaving";
// CHECK-LABEL: {{^}}point after-leaving @
// CHECK-NEXT: Local(a) open = {unknown(any)}
// CHECK-NEXT: Local(p) = {Local(a)}
// CHECK-NOT: {{^  [^ ]}}
// CHECK-LABEL: {{^}}point leaving-body @
// CHECK-NEXT: Local(q) = {This.Field(p).Deref, null}
// CHECK-NOT: {{^  [^ ]}}
}
