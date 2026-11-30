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
// CHECK-LABEL: root fg_Pointer(_pValue) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [&Global(g_Value)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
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
// CHECK-NEXT: context 4 default-argument in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = default _pValue  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call direct fg_Pointer [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B10
// CHECK:  B2
// CHECK-NEXT: %3 = deref %2  ;{{.*}}
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: %5 = default _pValue  ;{{.*}} ctx 2
// CHECK-NEXT: %6 = call direct fg_Pointer [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B10
// CHECK:  B3
// CHECK-NEXT: %7 = deref %6  ;{{.*}}
// CHECK-NEXT: %8 = load %7  ;{{.*}}
// CHECK-NEXT: %9 = compute [%4, %8]  ;{{.*}}
// CHECK-NEXT: %10 = default _pValue throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4 !B10
// CHECK:  B4
// CHECK-NEXT: %11 = call direct fg_Nested [%10] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B10
// CHECK:  B5
// CHECK-NEXT: %12 = compute [%9, %11]  ;{{.*}}
// CHECK-NEXT: default Temporary#1(CXXDefaultArgExpr) _Object throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6 !B10
// CHECK:  B6
// CHECK-NEXT: decl Temporary#1(CXXDefaultArgExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %13 = call direct fg_Object [obj Temporary#1(CXXDefaultArgExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B7 !B8
// CHECK:  B7
// CHECK-NEXT: %14 = compute [%12, %13]  ;{{.*}}
// CHECK-NEXT: ret [%14]  ;{{.*}}
// CHECK-NEXT: dtor Temporary#1(CXXDefaultArgExpr) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(CXXDefaultArgExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B8
// CHECK-NEXT: dtor Temporary#1(CXXDefaultArgExpr) CObject::~CObject  ;{{.*}} ctx 4
// CHECK-NEXT: expire Temporary#1(CXXDefaultArgExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B10
// CHECK-LABEL: root fg_Nested(_pValue) default-argument
// CHECK-NEXT: context 1 default-argument in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = default _pValue  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call direct fg_Pointer [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK-LABEL: root fg_Object(_Object) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct ReturnSlot CObject::CObject [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [obj ReturnSlot]  ;{{.*}}
// CHECK-NEXT: goto -> B3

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
// CHECK-NEXT: goto -> B2 !B11
// CHECK:  B2
// CHECK-NEXT: decl Local(Members).Field(m_aObjects).Elem(0)  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: %1 = default _pValue  ;{{.*}} ctx 2
// CHECK-NEXT: construct Local(Members).Field(m_aObjects).Elem(*) CObject::CObject [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B4 !B9
// CHECK:  B4
// CHECK-NEXT: decl Local(Members)  ;{{.*}}
// CHECK-NEXT: default m_pSelf [&Local(Defaults)]  ;{{.*}} ctx 3
// CHECK-NEXT: default m_Value [&Local(Defaults)]  ;{{.*}} ctx 4
// CHECK-NEXT: construct Local(Defaults).Field(m_aObjects).Elem(0) CObject::CObject [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B8
// CHECK:  B5
// CHECK-NEXT: decl Local(Defaults).Field(m_aObjects).Elem(0)  ;{{.*}}
// CHECK-NEXT: construct Local(Defaults).Field(m_aObjects).Elem(1) CObject::CObject [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B7
// CHECK:  B6
// CHECK-NEXT: decl Local(Defaults).Field(m_aObjects).Elem(1)  ;{{.*}}
// CHECK-NEXT: decl Local(Defaults)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(Members).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %3 = load Local(Defaults).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %4 = compute [%2, %3]  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: dtor Local(Defaults) CMembers::~CMembers  ;{{.*}}
// CHECK-NEXT: scopeend Local(Defaults)  ;{{.*}}
// CHECK-NEXT: dtor Local(Members) CMembers::~CMembers  ;{{.*}}
// CHECK-NEXT: scopeend Local(Members)  ;{{.*}}
// CHECK-NEXT: goto -> B10
// CHECK:  B7
// CHECK-NEXT: dtor Local(Defaults).Field(m_aObjects).Elem(0) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Local(Defaults).Field(m_aObjects).Elem(0)  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: dtor Local(Members) CMembers::~CMembers  ;{{.*}}
// CHECK-NEXT: scopeend Local(Members)  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B9
// CHECK-NEXT: dtor Local(Members).Field(m_aObjects).Elem(0) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Local(Members).Field(m_aObjects).Elem(0)  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK-LABEL: root CObject::CObject(_pValue) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [null]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root CMembers::m_pSelf default-initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init This.Field(m_pSelf) [&This.Field(m_Value)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root CMembers::m_Value default-initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init This.Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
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
// CHECK-NEXT: goto -> B2 !B7
// CHECK:  B2
// CHECK-NEXT: decl Local(Array).Field(m_aObjects).Elem(0)  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: %1 = default _pValue  ;{{.*}} ctx 2
// CHECK-NEXT: construct Local(Array).Field(m_aObjects).Elem(*) CObject::CObject [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B4 !B5
// CHECK:  B4
// CHECK-NEXT: decl Local(Array)  ;{{.*}}
// CHECK-NEXT: dtor Local(Array) CArray::~CArray  ;{{.*}}
// CHECK-NEXT: scopeend Local(Array)  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B5
// CHECK-NEXT: dtor Local(Array).Field(m_aObjects).Elem(0) CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Local(Array).Field(m_aObjects).Elem(0)  ;{{.*}}
// CHECK-NEXT: goto -> B7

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

// A default member initializer in an array filler: its root applied at the
// elements the filler makes.
struct CWithDefault {
  int m_Value = 4;
};
void fg_FillerDefault() { CWithDefault aValues[2]{{1}}; }
// CHECK-LABEL: root fg_FillerDefault function
// CHECK-NEXT: context 1 filler in 0
// CHECK-NEXT: context 2 default-initializer in 1
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(aValues).Elem(0).Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: default m_Value [&Local(aValues).Elem(*)]  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: decl Local(aValues)  ;{{.*}}
// CHECK-NEXT: scopeend Local(aValues)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK-LABEL: root CWithDefault::m_Value default-initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init This.Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2

