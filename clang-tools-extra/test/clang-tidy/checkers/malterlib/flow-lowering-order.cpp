// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: order}}" %s -- -std=c++2c -I %S/Inputs 2>/dev/null | FileCheck %s

// The order of making (LOWERING.md §5.11): of the objects one `ends` ends,
// which was made before which, by the dominance of the instructions that
// make them; "?" where neither dominates. The IR states no order.
struct D {
  D();
  ~D();
  int v;
};
struct H {
  H();
  ~H();
};
struct A {
  const H &r;
};
void fg_Use(int);
void fg_Locals() {
  D First;
  A Aggregate{H()};
  D Second;
  fg_Use(First.v + Second.v);
}
int fg_Conditional(bool _bChoose) {
  return (_bChoose ? D().v : 0) + D().v;
}
void fg_Loop(int _n) {
  for (int i = 0; i < _n; ++i) {
    D Inner;
    fg_Use(Inner.v);
  }
}

// CHECK-LABEL: root fg_Locals
// CHECK-NEXT: Local(First) before Temporary#1(MaterializeTemporaryExpr)
// CHECK-NEXT: Local(First) before Local(Aggregate)
// CHECK-NEXT: Local(First) before Local(Second)
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) before Local(Aggregate)
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) before Local(Second)
// CHECK-NEXT: Local(Aggregate) before Local(Second)
// CHECK-LABEL: root fg_Conditional
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Loop
