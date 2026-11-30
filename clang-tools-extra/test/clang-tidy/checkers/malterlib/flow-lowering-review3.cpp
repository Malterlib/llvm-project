// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++2c -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope
// The third review of the lowering (L1 to L10, O1, O2), each case named by
// it. The verifier's run (flow-lowering-verify.cpp) checks these too: every
// use of a frame object while it is alive, and every landing's `unwound` set.
//
// THE LIMIT (LOWERING.md §5.6), stated once: an exceptional way carries no
// destructor events. Its landing is one `unwound` of the frame places whose
// scopes it leaves; the destructors that run only because an exception
// passes (of the parts of an object whose construction threw, of the
// objects of a scope on its exceptional way), a deallocation of a `new`
// whose initialization threw and a cleanup function are not represented.
// The same objects' ends on normal ways are, with their destructors.
using size_t = decltype(sizeof 0);
struct CObject {
  CObject();
  CObject(int);
  CObject(const CObject &);
  ~CObject();
  int m_Value;
  int *f_Pointer();
};
struct CPair {
// CHECK-LABEL: root CPair::~CPair function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ends [This.Field(m_First) CObject::~CObject, This.Field(m_Second) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  CObject m_First;
  CObject m_Second;
};
struct CArena {
  CArena();
  ~CArena();
};
void *operator new(size_t, CArena &);
void operator delete(void *, CArena &) noexcept;
struct CException {
  CException();
  CException(const CException &);
  ~CException();
};
CObject fg_Make();
int fg_Throw();
void fg_Use(int);
int fg_Read(const CObject &, int);

// L1, L2: the parts of an object under construction, made by a call's
// result, in the return slot or the exception object: no landing lists a
// part; the landing is the plain `unwound` of the frame places.
void fg_L1PartByCall() { CPair Pair{fg_Make(), CObject(fg_Throw())}; }
// CHECK-LABEL: root fg_L1PartByCall function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Make -> Local(Pair).Field(m_First) throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: %1 = call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: construct Local(Pair).Field(m_Second) CObject::CObject [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B6
// CHECK:  B4
// CHECK-NEXT: decl Local(Pair)  ;{{.*}}
// CHECK-NEXT: ends [Local(Pair) CPair::~CPair]  ;{{.*}}
// CHECK-NEXT: goto -> B5
CPair fg_L2Return() { return CPair{CObject(), CObject(fg_Throw())}; }
// CHECK-LABEL: root fg_L2Return function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct ReturnSlot.Field(m_First) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: %1 = call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: construct ReturnSlot.Field(m_Second) CObject::CObject [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B6
// CHECK:  B4
// CHECK-NEXT: ret [obj ReturnSlot]  ;{{.*}}
// CHECK-NEXT: goto -> B5
void fg_L2Throw() { throw CPair{CObject(), CObject(fg_Throw())}; }
// CHECK-LABEL: root fg_L2Throw function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Exception#1(CXXThrowExpr).Field(m_First) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: %1 = call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: construct Exception#1(CXXThrowExpr).Field(m_Second) CObject::CObject [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B6
// CHECK:  B4
// CHECK-NEXT: decl Exception#1(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#1(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B6

// L3: a default's temporaries when the default throws after making them: the
// landing of the use lists nothing of the default's.
void fg_Defaulted(int _Value = fg_Read(CObject(), fg_Throw()));
void fg_L3Default() { fg_Defaulted(); }
// CHECK-LABEL: root fg_L3Default function
// CHECK-NEXT: context 1 default-argument in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = default _Value throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: call direct fg_Defaulted [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: unwound [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK-LABEL: root fg_Defaulted(_Value) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl kept Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %1 = call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: %2 = call direct fg_Read [&Temporary#1(MaterializeTemporaryExpr), %1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B6
// CHECK:  B4
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B5

// L4: a destructor whose body throws: its members' destructors on that way
// are not stated.
struct CThrowingDestructor {
  CObject m_First;
  CObject m_Second;
  ~CThrowingDestructor() noexcept(false) { fg_Throw(); }
// CHECK-LABEL: root CThrowingDestructor::~CThrowingDestructor function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ends [This.Field(m_First) CObject::~CObject, This.Field(m_Second) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B3
};

// L5: a temporary a reference member binds through a default member
// initializer in braces is extended by the variable the braces initialize,
// as when it is written.
struct CReferenceMember {
  const CObject &m_Object = CObject();
  int m_Other = 0;
};
void fg_L5Default() {
// CHECK-LABEL: root fg_L5Default function
// CHECK-NEXT: context 1 default-initializer in 0
// CHECK-NEXT: context 2 default-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = default m_Object throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: store init Local(Holder).Field(m_Object) [%1]  ;{{.*}}
// CHECK-NEXT: %2 = default m_Other  ;{{.*}} ctx 2
// CHECK-NEXT: store init Local(Holder).Field(m_Other) [%2]  ;{{.*}}
// CHECK-NEXT: decl Local(Holder)  ;{{.*}}
// CHECK-NEXT: %3 = load Local(Holder).Field(m_Object)  ;{{.*}}
// CHECK-NEXT: %4 = deref %3  ;{{.*}}
// CHECK-NEXT: %5 = field %4 m_Value  ;{{.*}}
// CHECK-NEXT: %6 = load %5  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%6] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Local(Holder), Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: unwound [Local(Holder), Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK-LABEL: root CReferenceMember::m_Object default-initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: decl kept Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: store bind This.Field(m_Object) [&Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK-LABEL: root CReferenceMember::m_Other default-initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init This.Field(m_Other) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  CReferenceMember Holder{};
  fg_Use(Holder.m_Object.m_Value);
}
void fg_L5Written() {
// CHECK-LABEL: root fg_L5Written function
// CHECK-NEXT: context 1 default-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: store bind Local(Holder).Field(m_Object) [&Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: %1 = default m_Other  ;{{.*}} ctx 1
// CHECK-NEXT: store init Local(Holder).Field(m_Other) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(Holder)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(Holder).Field(m_Object)  ;{{.*}}
// CHECK-NEXT: %3 = deref %2  ;{{.*}}
// CHECK-NEXT: %4 = field %3 m_Value  ;{{.*}}
// CHECK-NEXT: %5 = load %4  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Local(Holder), Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: unwound [Local(Holder), Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
  CReferenceMember Holder{CObject()};
  fg_Use(Holder.m_Object.m_Value);
}

// L6: an initializer's full expression ends after the store or construction
// that initializes, for every kind of initializer: a constructor's member
// initializer, a default member initializer it runs, a global's.
struct CInitialized {
  int m_Value;
  int m_Default = CObject().m_Value;
  int *m_pPointer;
  CInitialized() : m_Value(CObject().m_Value), m_pPointer(CObject().f_Pointer()) {}
// CHECK-LABEL: root CInitialized::CInitialized function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B8
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %1 = load Temporary#1(MaterializeTemporaryExpr).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: store init This.Field(m_Value) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_Value)  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: construct Temporary#2(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B8
// CHECK:  B3
// CHECK-NEXT: decl Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %2 = load Temporary#2(MaterializeTemporaryExpr).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: store init This.Field(m_Default) [%2]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_Default)  ;{{.*}}
// CHECK-NEXT: ends [Temporary#2(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: construct Temporary#3(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B8
// CHECK:  B4
// CHECK-NEXT: decl Temporary#3(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %3 = call direct CObject::f_Pointer [Temporary#3(MaterializeTemporaryExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B6
// CHECK:  B5
// CHECK-NEXT: store init This.Field(m_pPointer) [%3]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_pPointer)  ;{{.*}}
// CHECK-NEXT: ends [Temporary#3(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B6
// CHECK-NEXT: unwound [Temporary#3(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B8
};
int *g_pFromTemporary = CObject().f_Pointer();
// CHECK-LABEL: root g_pFromTemporary initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %1 = call direct CObject::f_Pointer [Temporary#1(MaterializeTemporaryExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: store init Global(g_pFromTemporary) [%1]  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: unwound [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
void fg_L6Local() {
// CHECK-LABEL: root fg_L6Local function
// CHECK-NEXT: context 1 static-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B11
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %1 = load Temporary#1(MaterializeTemporaryExpr).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: store init Local(Value) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(Value)  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: once Global(StaticValue) -> B3 B7
// CHECK:  B3
// CHECK-NEXT: construct Temporary#2(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B4 !B6
// CHECK:  B4
// CHECK-NEXT: decl Temporary#2(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = load Temporary#2(MaterializeTemporaryExpr).Field(m_Value)  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: store init Global(StaticValue) [%2]  ;{{.*}}
// CHECK-NEXT: ends [Temporary#2(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B7
// CHECK:  B6
// CHECK-NEXT: unwound [Local(Value)]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B11
// CHECK:  B7
// CHECK-NEXT: %3 = load Local(Value)  ;{{.*}}
// CHECK-NEXT: %4 = load Global(StaticValue)  ;{{.*}}
// CHECK-NEXT: %5 = compute [%3, %4]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B8 !B9
// CHECK:  B8
// CHECK-NEXT: ends [Local(Value)]  ;{{.*}}
// CHECK-NEXT: goto -> B10
// CHECK:  B9
// CHECK-NEXT: unwound [Local(Value)]  ;{{.*}}
// CHECK-NEXT: goto -> B11
  int Value = CObject().m_Value;
  static int StaticValue = CObject().m_Value;
  fg_Use(Value + StaticValue);
}

// L7: a local's initializer that throws inside a handler leaves the handled
// exception object: the landing unwinds it.
void fg_L7() {
// CHECK-LABEL: root fg_L7 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Exception#1(CXXThrowExpr) CException::CException throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: decl Exception#1(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#1(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B3
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4 !B11
// CHECK:  B4
// CHECK-NEXT: catchparam Local(Caught)  ;{{.*}}
// CHECK-NEXT: construct Local(Caught) CException::CException [unknown]  ;{{.*}}
// CHECK-NEXT: decl Local(Caught)  ;{{.*}}
// CHECK-NEXT: %1 = call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B9
// CHECK:  B5
// CHECK-NEXT: construct Local(Local) CObject::CObject [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B8
// CHECK:  B6
// CHECK-NEXT: decl Local(Local)  ;{{.*}}
// CHECK-NEXT: ends [Local(Caught) CException::~CException, Local(Local) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: ends [maybe Exception#1(CXXThrowExpr) CException::~CException]  ;{{.*}}
// CHECK-NEXT: goto -> B10
// CHECK:  B8
// CHECK-NEXT: unwound [Exception#1(CXXThrowExpr), Local(Caught)]  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B9
// CHECK-NEXT: unwound [Exception#1(CXXThrowExpr), Local(Caught)]  ;{{.*}}
// CHECK-NEXT: goto -> B11
  try {
    throw CException();
  } catch (CException Caught) {
    CObject Local(fg_Throw());
  }
}

// L8: a `new` whose initialization throws: no deallocation in the landing.
void fg_L8() {
// CHECK-LABEL: root fg_L8 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(Arena) CArena::CArena throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B12
// CHECK:  B2
// CHECK-NEXT: decl Local(Arena)  ;{{.*}}
// CHECK-NEXT: %1 = call language operator new [num, &Local(Arena)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B10
// CHECK:  B3
// CHECK-NEXT: %2 = call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B9
// CHECK:  B4
// CHECK-NEXT: construct Heap#1(CXXNewExpr) CObject::CObject [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B8
// CHECK:  B5
// CHECK-NEXT: store init Local(pObject) [&Heap#1(CXXNewExpr)]  ;{{.*}}
// CHECK-NEXT: decl Local(pObject)  ;{{.*}}
// CHECK-NEXT: %3 = load Local(pObject)  ;{{.*}}
// CHECK-NEXT: %4 = deref %3  ;{{.*}}
// CHECK-NEXT: %5 = field %4 m_Value  ;{{.*}}
// CHECK-NEXT: %6 = load %5  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%6] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B7
// CHECK:  B6
// CHECK-NEXT: ends [Local(Arena) CArena::~CArena, Local(pObject)]  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B7
// CHECK-NEXT: unwound [Local(Arena), Local(pObject)]  ;{{.*}}
// CHECK-NEXT: goto -> B12
// CHECK:  B8
// CHECK-NEXT: unwound [Local(Arena)]  ;{{.*}}
// CHECK-NEXT: goto -> B12
// CHECK:  B9
// CHECK-NEXT: unwound [Local(Arena)]  ;{{.*}}
// CHECK-NEXT: goto -> B12
// CHECK:  B10
// CHECK-NEXT: unwound [Local(Arena)]  ;{{.*}}
// CHECK-NEXT: goto -> B12
  CArena Arena;
  CObject *pObject = new (Arena) CObject(fg_Throw());
  fg_Use(pObject->m_Value);
}

// O1: a lambda called in place in a default member initializer is inlined
// wherever the initializer is used, in a constructor and in braces.
struct CInlined {
  int m_Value;
  int m_Copy = [&] { return m_Value; }();
};
struct CConstructed {
  int m_Value;
  int m_Copy = [&] { return m_Value; }();
  CConstructed() : m_Value(1) {}
// CHECK-LABEL: root CConstructed::CConstructed function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init This.Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_Value)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(this) [&This]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %2 = load This.Field(m_Value)  ;{{.*}} ctx 1
// CHECK-NEXT: %1 = move [%2]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: store init This.Field(m_Copy) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_Copy)  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
};
void fg_O1() {
// CHECK-LABEL: root fg_O1 function
// CHECK-NEXT: context 1 default-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(InBraces).Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: default m_Copy [&Local(InBraces)]  ;{{.*}} ctx 1
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: decl Local(InBraces)  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: construct Local(InConstructor) CConstructed::CConstructed throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: decl Local(InConstructor)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(InConstructor).Field(m_Copy)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(InBraces).Field(m_Copy)  ;{{.*}}
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%3] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Local(InBraces), Local(InConstructor)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B4
// CHECK-NEXT: unwound [Local(InBraces), Local(InConstructor)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B5
// CHECK-NEXT: unwound [Local(InBraces)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK-LABEL: root CInlined::m_Copy default-initializer
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(this) [&This]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl kept Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %2 = load This.Field(m_Value)  ;{{.*}} ctx 1
// CHECK-NEXT: %1 = move [%2]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: store init This.Field(m_Copy) [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B4
  CInlined InBraces{2};
  CConstructed InConstructor;
  fg_Use(InConstructor.m_Copy + InBraces.m_Copy);
}

// O2: the explicit object parameter taken by reference is `This`; taken by
// value, a local copy.
struct CExplicit {
  int m_Value;
  void f_Implicit() { fg_Use(m_Value); }
// CHECK-LABEL: root CExplicit::f_Implicit function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load This.Field(m_Value)  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
  void f_ByReference(this CExplicit &_Self) { fg_Use(_Self.m_Value); }
// CHECK-LABEL: root CExplicit::f_ByReference function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load This.Field(m_Value)  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
  void f_ByValue(this CExplicit _Self) { fg_Use(_Self.m_Value); }
// CHECK-LABEL: root CExplicit::f_ByValue function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Self) _Self  ;{{.*}}
// CHECK-NEXT: decl Local(_Self)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_Self).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
};

