// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope

// An exceptional edge after each instruction that can throw, to the handlers
// of its `try` or out of the function, through the destructors of what is
// alive (LOWERING.md §5.6).
struct CObject {
  CObject();
  ~CObject();
  int m_Value;
};
void fg_Throw();
void fg_NoThrow() noexcept;

// Each call that can throw ends its block with an exceptional successor: to
// the handlers of its `try`, through the destructors of what was made in it,
// or out of the function through all of them; a noexcept one doesn't.
int fg_Unwind() {
// CHECK-LABEL: root fg_Unwind function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(Outer) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B12
// CHECK:  B2
// CHECK-NEXT: decl Local(Outer)  ;{{.*}}
// CHECK-NEXT: construct Local(Inner) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B8
// CHECK:  B3
// CHECK-NEXT: decl Local(Inner)  ;{{.*}}
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B7
// CHECK:  B4
// CHECK-NEXT: call direct fg_NoThrow  ;{{.*}}
// CHECK-NEXT: dtor Local(Inner) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(Inner)  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B10
// CHECK:  B6
// CHECK-NEXT: %1 = load Local(Outer).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: dtor Local(Outer) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(Outer)  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B7
// CHECK-NEXT: dtor Local(Inner) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(Inner)  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: dispatch -> B9 !B10
// CHECK:  B9
// CHECK-NEXT: catchparam Local(Error)  ;{{.*}}
// CHECK-NEXT: decl Local(Error)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(Error)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: scopeend Local(Error)  ;{{.*}}
// CHECK-NEXT: dtor Local(Outer) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(Outer)  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B10
// CHECK-NEXT: dtor Local(Outer) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(Outer)  ;{{.*}}
// CHECK-NEXT: goto -> B12
  CObject Outer;
  try {
    CObject Inner;
    fg_Throw();
    fg_NoThrow();
  } catch (int Error) {
    return Error;
  }
  fg_Throw();
  return Outer.m_Value;
}

// A handler that doesn't catch everything goes on to the enclosing one.
int fg_Nested() {
// CHECK-LABEL: root fg_Nested function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4 !B5
// CHECK:  B4
// CHECK-NEXT: catchparam Local(<anonymous>)  ;{{.*}}
// CHECK-NEXT: decl Local(<anonymous>)  ;{{.*}}
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: scopeend Local(<anonymous>)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B5
// CHECK-NEXT: dispatch -> B6
// CHECK:  B6
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B7
  try {
    try {
      fg_Throw();
    } catch (float) {
      return 1;
    }
  } catch (...) {
    return 2;
  }
  return 0;
}

// A throw goes only where its exception does; the temporary of a full
// expression ends on the way.
void fg_Throwing(bool _bThrow) {
// CHECK-LABEL: root fg_Throwing function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_bThrow) _bThrow  ;{{.*}}
// CHECK-NEXT: decl Local(_bThrow)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_bThrow)  ;{{.*}}
// CHECK-NEXT: branch %1 -> B2 B4
// CHECK:  B2
// CHECK-NEXT: construct Exception#2(CXXThrowExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B8
// CHECK:  B3
// CHECK-NEXT: decl Exception#2(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#2(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B8
// CHECK:  B4
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B8
// CHECK:  B5
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B8
// CHECK:  B6
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: dtor Temporary#1(MaterializeTemporaryExpr) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B7
  if (_bThrow)
    throw CObject();
  fg_Throw(), CObject().m_Value;
}

// A part of braces made is destroyed when a later part throws, until the
// object begins.
struct CPair {
// CHECK-LABEL: root CPair::~CPair function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: dtor This.Field(m_Second) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: dtor This.Field(m_First) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: goto -> B2
  CObject m_First;
  CObject m_Second;
};
int fg_Braces() {
// CHECK-LABEL: root fg_Braces function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(Pair).Field(m_First) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Local(Pair).Field(m_First)  ;{{.*}}
// CHECK-NEXT: construct Local(Pair).Field(m_Second) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: decl Local(Pair).Field(m_Second)  ;{{.*}}
// CHECK-NEXT: decl Local(Pair)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(Pair).Field(m_First).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: dtor Local(Pair) CPair::~CPair  ;{{.*}}
// CHECK-NEXT: scopeend Local(Pair)  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: dtor Local(Pair).Field(m_First) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Local(Pair).Field(m_First)  ;{{.*}}
// CHECK-NEXT: goto -> B6
  CPair Pair{CObject(), CObject()};
  return Pair.m_First.m_Value;
}

