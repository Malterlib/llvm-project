// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: order}}" %s -- -std=c++2c -I %S/Inputs 2>/dev/null | FileCheck %s

// The order of making (LOWERING.md §5.11): of the objects one `ends` ends,
// which was made before which, where the language sequences their making,
// by the dominance of the instructions that make them; "?" where neither
// dominates or the language leaves the order open. The IR states no order.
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
// Only where the language sequences the making (L9): the operands of `+` and
// a call's arguments are not; a comma's, braces', an assignment's (the
// right first) and a call's callee before its arguments are.
struct E {
  E();
  E(int);
  ~E();
  int v;
  int f_Get(const E &) const;
};
struct P {
  const E &First;
  const E &Second;
};
void fg_Take(const E &, const E &);
void fg_Unsequenced() { fg_Use(E(1).v + E(2).v); }
void fg_Arguments() { fg_Take(E(1), E(2)); }
void fg_Comma() { fg_Use((E(1).v, E(2).v)); }
void fg_Braces() { P Pair{E(1), E(2)}; }
void fg_Callee() { fg_Use(E(1).f_Get(E(2))); }
void fg_Assignment(int &_Value) { _Value = E(1).v + 0, _Value += E(2).v; }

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
// CHECK-LABEL: root fg_Unsequenced
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Arguments
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Comma
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) before Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Braces
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) before Local(Pair)
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) before Temporary#2(MaterializeTemporaryExpr)
// CHECK-NEXT: Temporary#2(MaterializeTemporaryExpr) before Local(Pair)
// CHECK-LABEL: root fg_Callee
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) before Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Assignment
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) before Temporary#2(MaterializeTemporaryExpr)
