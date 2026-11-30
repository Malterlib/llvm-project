// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope

// Default arguments and default member initializers lowered at each use, in a
// context of their own; the array filler at every element it fills; the
// element-wise copy of an array (LOWERING.md §5.3, §5.4).
struct CObject {
  CObject(int *_pValue = nullptr);
  ~CObject();
  int *m_pValue;
};
int g_Value;
int *fg_Pointer(int *_pValue = &g_Value);
int fg_Object(CObject _Object = CObject(&g_Value));
int fg_Nested(int *_pValue = fg_Pointer());

// A default argument at each use, in a context of its own; a default whose
// default is used, nested; a class default made in the parameter object,
// destroyed at the end of the full expression.
int fg_Uses() { return *fg_Pointer() + *fg_Pointer() + fg_Nested() + fg_Object(); }
// CHECK-LABEL: root fg_Uses function
// CHECK-NEXT: context 1 default-argument in 0
// CHECK-NEXT: context 2 default-argument in 0
// CHECK-NEXT: context 3 default-argument in 0
// CHECK-NEXT: context 4 default-argument in 3
// CHECK-NEXT: context 5 default-argument in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct fg_Pointer [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B14
// CHECK:  B2
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = load %2  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: %4 = call direct fg_Pointer [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B14
// CHECK:  B4
// CHECK-NEXT: %5 = deref %4  ;{{.*}}
// CHECK-NEXT: %6 = load %5  ;{{.*}}
// CHECK-NEXT: %7 = compute [%3, %6]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: %8 = call direct fg_Pointer [&Global(g_Value)] throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B6 !B14
// CHECK:  B6
// CHECK-NEXT: %9 = call direct fg_Nested [%8] throws  ;{{.*}}
// CHECK-NEXT: goto -> B7 !B14
// CHECK:  B7
// CHECK-NEXT: %10 = compute [%7, %9]  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: construct Temporary#1(CXXDefaultArgExpr) CObject::CObject [&Global(g_Value)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B9 !B14
// CHECK:  B9
// CHECK-NEXT: decl Temporary#1(CXXDefaultArgExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10
// CHECK:  B10
// CHECK-NEXT: %11 = call direct fg_Object [obj Temporary#1(CXXDefaultArgExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B11 !B12
// CHECK:  B11
// CHECK-NEXT: %12 = compute [%10, %11]  ;{{.*}}
// CHECK-NEXT: dtor Temporary#1(CXXDefaultArgExpr) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(CXXDefaultArgExpr)  ;{{.*}}
// CHECK-NEXT: ret [%12]  ;{{.*}}
// CHECK-NEXT: goto -> B13
// CHECK:  B12
// CHECK-NEXT: dtor Temporary#1(CXXDefaultArgExpr) CObject::~CObject  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#1(CXXDefaultArgExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B14

// A default member initializer used in braces, whose `this` is the object the
// braces make; the array filler, at every element it fills.
struct CMembers {
// CHECK-LABEL: root CMembers::~CMembers function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: dtor This.Field(m_aObjects) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: goto -> B2
  int *m_pSelf = &m_Value;
  int m_Value = 3;
  CObject m_aObjects[2];
};
int fg_Aggregate() { CMembers Members{nullptr, 1, {&g_Value}}; CMembers Defaults{.m_aObjects = {&g_Value, &g_Value}}; return Members.m_Value + Defaults.m_Value; }
// CHECK-LABEL: root fg_Aggregate function
// CHECK-NEXT: context 1 filler in 0
// CHECK-NEXT: context 2 default-argument in 1
// CHECK-NEXT: context 3 default-initializer in 0
// CHECK-NEXT: context 4 default-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(Members).Field(m_pSelf) [null]  ;{{.*}}
// CHECK-NEXT: store init Local(Members).Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: construct Local(Members).Field(m_aObjects).Elem(0) CObject::CObject [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B10
// CHECK:  B2
// CHECK-NEXT: construct Local(Members).Field(m_aObjects).Elem(*) CObject::CObject [null] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3 !B10
// CHECK:  B3
// CHECK-NEXT: decl Local(Members)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: store init Local(Defaults).Field(m_pSelf) [&Local(Defaults).Field(m_Value)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: store init Local(Defaults).Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: construct Local(Defaults).Field(m_aObjects).Elem(0) CObject::CObject [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B8
// CHECK:  B6
// CHECK-NEXT: construct Local(Defaults).Field(m_aObjects).Elem(1) CObject::CObject [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B7 !B8
// CHECK:  B7
// CHECK-NEXT: decl Local(Defaults)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(Members).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(Defaults).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: dtor Local(Defaults) CMembers::~CMembers  ;{{.*}}
// CHECK-NEXT: scopeend Local(Defaults)  ;{{.*}}
// CHECK-NEXT: dtor Local(Members) CMembers::~CMembers  ;{{.*}}
// CHECK-NEXT: scopeend Local(Members)  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B8
// CHECK-NEXT: dtor Local(Members) CMembers::~CMembers  ;{{.*}}
// CHECK-NEXT: scopeend Local(Members)  ;{{.*}}
// CHECK-NEXT: goto -> B10
struct CArray {
// CHECK-LABEL: root CArray::~CArray function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: dtor This.Field(m_aObjects) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: goto -> B2
  CObject m_aObjects[3];
};
void fg_Filler() { CArray Array{{&g_Value}}; }
// CHECK-LABEL: root fg_Filler function
// CHECK-NEXT: context 1 filler in 0
// CHECK-NEXT: context 2 default-argument in 1
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(Array).Field(m_aObjects).Elem(0) CObject::CObject [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: construct Local(Array).Field(m_aObjects).Elem(*) CObject::CObject [null] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: decl Local(Array)  ;{{.*}}
// CHECK-NEXT: dtor Local(Array) CArray::~CArray  ;{{.*}}
// CHECK-NEXT: scopeend Local(Array)  ;{{.*}}
// CHECK-NEXT: goto -> B4

// The element-wise copy of an array member: each element at an index that
// can't be told.
struct CInts {
// CHECK-LABEL: root CInts::CInts function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(#param0)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(#param0).Field(m_aValues).Elem(*)  ;{{.*}}
// CHECK-NEXT: store init This.Field(m_aValues).Elem(*) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_aValues)  ;{{.*}}
// CHECK-NEXT: goto -> B2
  int m_aValues[3];
};
CInts fg_Copy(CInts &_Other) { return _Other; }
// CHECK-LABEL: root fg_Copy function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(_Other) _Other  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct ReturnSlot CInts::CInts [&ParamReferent(_Other)]  ;{{.*}}
// CHECK-NEXT: ret [obj ReturnSlot]  ;{{.*}}
// CHECK-NEXT: goto -> B2

