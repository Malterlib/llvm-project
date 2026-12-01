// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope

// Lambdas called where they are written, inlined; those that leave, roots of
// their own (LOWERING.md §6).
int g_Value;
int fg_Take(int (*_pFunction)(int));

// Called where it is written: the body in the caller, the parameter given
// the argument, by-copy captures the closure's fields, a by-reference
// capture the caller's place, `this` the caller's.
struct CObject {
  int m_Value;
  int f_InPlace(int _Value) {
// CHECK-LABEL: root CObject::f_InPlace function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(Local) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(Local)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(Local)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(Local) [%1]  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(this) [&This]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: decl Local(_Add)  ;{{.*}} ctx 1
// CHECK-NEXT: store init Local(_Add) [num]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %3 = load Temporary#1(MaterializeTemporaryExpr).Field(Local)  ;{{.*}} ctx 1
// CHECK-NEXT: %4 = load Local(_Value)  ;{{.*}} ctx 1
// CHECK-NEXT: %5 = compute [%3, %4]  ;{{.*}} ctx 1
// CHECK-NEXT: %6 = load This.Field(m_Value)  ;{{.*}} ctx 1
// CHECK-NEXT: %7 = compute [%5, %6]  ;{{.*}} ctx 1
// CHECK-NEXT: %8 = load Local(_Add)  ;{{.*}} ctx 1
// CHECK-NEXT: %9 = compute [%7, %8]  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = move [%9]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ends [Local(_Add)]  ;{{.*}} ctx 1
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: ends [Local(Local)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
    int Local = 1;
    return [Local, &_Value, this](int _Add) { return Local + _Value + m_Value + _Add; }(2);
  }
};

// One that leaves: made where it is written, its body a root of its own, by
// copy `This.Field`, by reference `Captured`.
auto fg_Leaves(int _Value) {
// CHECK-LABEL: root fg_Leaves function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(Local) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(Local)  ;{{.*}}
// CHECK-NEXT: store bind ReturnSlot.Field(Local) [&Local(Local)]  ;{{.*}}
// CHECK-NEXT: %1 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: store init ReturnSlot.Field(_Value) [%1]  ;{{.*}}
// CHECK-NEXT: mkclosure leaves ReturnSlot <anonymous>  ;{{.*}}
// CHECK-NEXT: ret [obj ReturnSlot]  ;{{.*}}
// CHECK-NEXT: ends [Local(Local)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  int Local = 1;
  return [&Local, _Value] { return Local + _Value; };
// CHECK-LABEL: root fg_Leaves(int)::(lambda)::operator() lambda
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Captured(Local)  ;{{.*}}
// CHECK-NEXT: %2 = load This.Field(_Value)  ;{{.*}}
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B2
}

// A capture-less one converted to a function pointer leaves too.
int fg_Converted() { return fg_Take([](int _Value) { return _Value; }); }
// CHECK-LABEL: root fg_Converted function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: mkclosure leaves Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %1 = call direct fg_Converted()::(lambda)::operator int (*)(int) [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: %2 = call direct fg_Take [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK-LABEL: root fg_Converted()::(lambda)::operator() lambda
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root fg_Converted()::(lambda)::operator int (*)(int) function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: formfn fg_Converted()::(lambda)::operator()  ;{{.*}}
// CHECK-NEXT: ret [fn fg_Converted()::(lambda)::operator()]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// The lambda's static invoker is not a root: code generation fills its body
// (it calls the call operator); the conversion gives the call operator's
// value, which the invoker stands for, and a call through the pointer is an
// indirect call of the operator, by its declaration.
// CHECK-NOT: root fg_Converted()::(lambda)::__invoke

// A generic one, each instantiation of its call operator a root.
int fg_Generic() {
// CHECK-LABEL: root fg_Generic function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: mkclosure leaves Local(Function) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Local(Function)  ;{{.*}}
// CHECK-NEXT: %1 = call direct fg_Generic()::(lambda)::operator() [Local(Function), num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: %2 = call direct fg_Generic()::(lambda)::operator() [Local(Function), num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: %3 = compute [%2]  ;{{.*}}
// CHECK-NEXT: %4 = compute [%1, %3]  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: ends [Local(Function)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B4
// CHECK-NEXT: unwound [Local(Function)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B5
// CHECK-NEXT: unwound [Local(Function)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
  auto Function = [](auto _Value) { return _Value; };
// CHECK-LABEL: root fg_Generic()::(lambda)::operator()<instantiation> lambda
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root fg_Generic()::(lambda)::operator()<instantiation> lambda
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  return Function(1) + (int)Function(2.0);
}

