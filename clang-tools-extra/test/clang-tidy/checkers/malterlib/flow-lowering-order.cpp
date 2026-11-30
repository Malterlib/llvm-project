// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: order}}" %s -- -std=c++2c -I %S/Inputs 2>/dev/null | FileCheck %s

// The order of making (LOWERING.md §5.11): of the objects one `ends` ends,
// which was made before which, answered only of two named locals declared by
// different declaration statements, by the dominance of their `decl`s; "?"
// of anything else (temporaries, two declarators of one statement) and where
// neither dominates. The IR states no order.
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
// Of temporaries, "?" however the language sequences their making.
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
// Of the object of an overloaded `operator()` and of an explicit object
// member function and its arguments, "?" (they are temporaries).
struct S {
  S(const E &);
  ~S();
  int operator()(const E &) const;
  int f_Explicit(this const S &, const E &);
  int f_Implicit(const E &) const;
};
void fg_CallOperator() { fg_Use(S(E(1))(E(2))); }
void fg_ExplicitObject() { fg_Use(S(E(1)).f_Explicit(E(2))); }
void fg_ImplicitObject() { fg_Use(S(E(1)).f_Implicit(E(2))); }
// Two declarators of one declaration statement, and two init-captures (L4):
// "?".
void fg_Declarators() {
  D Left, Right;
  fg_Use(Left.v + Right.v);
}
int fg_Captures() {
  auto Lambda = [Left = D().v, Right = D().v] { return Left + Right; };
  return Lambda();
}

// CHECK-LABEL: root fg_Locals
// CHECK-NEXT: Local(First) ? Temporary#1(MaterializeTemporaryExpr)
// CHECK-NEXT: Local(First) before Local(Aggregate)
// CHECK-NEXT: Local(First) before Local(Second)
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Local(Aggregate)
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Local(Second)
// CHECK-NEXT: Local(Aggregate) before Local(Second)
// CHECK-LABEL: root fg_Conditional
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Loop
// CHECK-LABEL: root fg_Unsequenced
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Arguments
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Comma
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Braces
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Local(Pair)
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-NEXT: Local(Pair) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Callee
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Assignment
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_CallOperator
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#3(MaterializeTemporaryExpr)
// CHECK-NEXT: Temporary#2(MaterializeTemporaryExpr) ? Temporary#3(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_ExplicitObject
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#3(MaterializeTemporaryExpr)
// CHECK-NEXT: Temporary#2(MaterializeTemporaryExpr) ? Temporary#3(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_ImplicitObject
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#3(MaterializeTemporaryExpr)
// CHECK-NEXT: Temporary#2(MaterializeTemporaryExpr) ? Temporary#3(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Declarators
// CHECK-NEXT: Local(Left) ? Local(Right)
// CHECK-LABEL: root fg_Captures
// CHECK-NEXT: Temporary#1(MaterializeTemporaryExpr) ? Temporary#2(MaterializeTemporaryExpr)
// CHECK-LABEL: root fg_Captures()::(lambda)::operator()
