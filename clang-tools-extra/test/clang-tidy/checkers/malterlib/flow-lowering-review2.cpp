// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++2c -fblocks -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope
// Where objects are made and end, and what runs on an exception: a case for
// each defect of the second review of the lowering (N1 to N18), each named by
// it. The verifier's run (flow-lowering-verify.cpp) checks these mechanically.
using size_t = decltype(sizeof 0);
inline void *operator new(size_t, void *_pWhere) noexcept { return _pWhere; }
// CHECK-LABEL: root operator new function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(#param0)  ;{{.*}}
// CHECK-NEXT: decl Local(#param0)  ;{{.*}}
// CHECK-NEXT: param Local(_pWhere) _pWhere  ;{{.*}}
// CHECK-NEXT: decl Local(_pWhere)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_pWhere)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
void operator delete(void *, void *) noexcept;
struct CObject {
  CObject();
  CObject(int);
  CObject(const CObject &);
  ~CObject();
  int m_Value;
  int *f_Pointer() const;
};
void fg_Use(int);
void fg_Use(int *);
void fg_Use(const CObject &);
void fg_Use(const CObject &, int);
void fg_Throw();
int fg_Condition();

// N1: a function containing a generic lambda is a root; the lambda's call
// operator is a pattern, its instantiation a root of its own.
template <class t_CValue> void fg_Generic(t_CValue);
void fg_N1(int *_pValue) {
// CHECK-LABEL: root fg_N1 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_pValue) _pValue  ;{{.*}}
// CHECK-NEXT: decl Local(_pValue)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: mkclosure leaves Local(Lambda) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Local(Lambda)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(_pValue)  ;{{.*}}
// CHECK-NEXT: call direct fg_N1(int *)::(lambda)::operator() [Local(Lambda), %1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(Lambda)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: ends unwinding [Local(Lambda)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
  auto Lambda = [](auto _Value) { fg_Generic(_Value); };
// CHECK-LABEL: root fg_N1(int *)::(lambda)::operator()<instantiation> lambda
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: call direct fg_Generic [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
  Lambda(_pValue);
}

// N2: a static or thread-local reference is a slot holding an address, as a
// local one is.
int g_Value;
int &g_Reference = g_Value;
// CHECK-LABEL: root g_Reference initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store bind Global(g_Reference) [&Global(g_Value)]  ;{{.*}}
// CHECK-NEXT: decl kept Global(g_Reference)  ;{{.*}}
// CHECK-NEXT: goto -> B2
thread_local int &g_ThreadReference = g_Value;
// CHECK-LABEL: root g_ThreadReference initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store bind ThreadLocal(g_ThreadReference) [&Global(g_Value)]  ;{{.*}}
// CHECK-NEXT: decl kept ThreadLocal(g_ThreadReference)  ;{{.*}}
// CHECK-NEXT: goto -> B2
void fg_N2() {
// CHECK-LABEL: root fg_N2 function
// CHECK-NEXT: context 1 static-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: once Global(StaticReference) -> B2 B3
// CHECK:  B2
// CHECK-NEXT: store bind Global(StaticReference) [&Global(g_Value)]  ;{{.*}}
// CHECK-NEXT: decl kept Global(StaticReference)  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: store bind Local(LocalReference) [&Global(g_Value)]  ;{{.*}}
// CHECK-NEXT: decl Local(LocalReference)  ;{{.*}}
// CHECK-NEXT: %1 = load Global(StaticReference)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: store assign %2 [num]  ;{{.*}}
// CHECK-NEXT: %3 = load Local(LocalReference)  ;{{.*}}
// CHECK-NEXT: %4 = deref %3  ;{{.*}}
// CHECK-NEXT: store assign %4 [num]  ;{{.*}}
// CHECK-NEXT: %5 = load Global(g_Reference)  ;{{.*}}
// CHECK-NEXT: %6 = deref %5  ;{{.*}}
// CHECK-NEXT: store assign %6 [num]  ;{{.*}}
// CHECK-NEXT: %7 = load ThreadLocal(g_ThreadReference)  ;{{.*}}
// CHECK-NEXT: %8 = deref %7  ;{{.*}}
// CHECK-NEXT: store assign %8 [num]  ;{{.*}}
// CHECK-NEXT: ends [Local(LocalReference)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
  static int &StaticReference = g_Value;
  int &LocalReference = g_Value;
  StaticReference = 1;
  LocalReference = 2;
  g_Reference = 3;
  g_ThreadReference = 4;
}

// N3: where lifetimes end, one set of ends, in no order; of a range-for the
// loop's own variables with the element's.
struct CRange {
  CObject *begin();
  CObject *end();
};
CRange fg_Range();
void fg_N3() {
// CHECK-LABEL: root fg_N3 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(First) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B20
// CHECK:  B2
// CHECK-NEXT: decl Local(First)  ;{{.*}}
// CHECK-NEXT: construct Local(Second) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B18
// CHECK:  B3
// CHECK-NEXT: decl Local(Second)  ;{{.*}}
// CHECK-NEXT: call direct fg_Range -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B17
// CHECK:  B4
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: store bind Local(__range1) [&Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: decl Local(__range1)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(__range1)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = call language CRange::begin [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B16
// CHECK:  B5
// CHECK-NEXT: store init Local(__begin1) [%3]  ;{{.*}}
// CHECK-NEXT: decl Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %4 = load Local(__range1)  ;{{.*}}
// CHECK-NEXT: %5 = deref %4  ;{{.*}}
// CHECK-NEXT: %6 = call language CRange::end [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B15
// CHECK:  B6
// CHECK-NEXT: store init Local(__end1) [%6]  ;{{.*}}
// CHECK-NEXT: decl Local(__end1)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: %7 = load Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %8 = load Local(__end1)  ;{{.*}}
// CHECK-NEXT: %9 = compute ne [%7, %8]  ;{{.*}}
// CHECK-NEXT: branch %9 -> B8 B14
// CHECK:  B8
// CHECK-NEXT: %10 = load Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %11 = deref %10  ;{{.*}}
// CHECK-NEXT: %12 = addr %11  ;{{.*}}
// CHECK-NEXT: construct Local(Each) CObject::CObject [%12] throws  ;{{.*}}
// CHECK-NEXT: goto -> B9 !B13
// CHECK:  B9
// CHECK-NEXT: decl Local(Each)  ;{{.*}}
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B10 !B12
// CHECK:  B10
// CHECK-NEXT: ends [Local(Each) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B11
// CHECK-NEXT: %13 = load Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %14 = ptradd [%13, num]  ;{{.*}}
// CHECK-NEXT: store assign Local(__begin1) [%14]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B12
// CHECK-NEXT: ends unwinding [Local(Each) CObject::~CObject, Local(First) CObject::~CObject, Local(Second) CObject::~CObject, Local(__begin1), Local(__end1), Local(__range1), Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B20
// CHECK:  B13
// CHECK-NEXT: ends unwinding [Local(First) CObject::~CObject, Local(Second) CObject::~CObject, Local(__begin1), Local(__end1), Local(__range1), Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B20
// CHECK:  B14
// CHECK-NEXT: ends [Local(First) CObject::~CObject, Local(Second) CObject::~CObject, Local(__begin1), Local(__end1), Local(__range1), Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B19
// CHECK:  B15
// CHECK-NEXT: ends unwinding [Local(First) CObject::~CObject, Local(Second) CObject::~CObject, Local(__begin1), Local(__range1), Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B20
// CHECK:  B16
// CHECK-NEXT: ends unwinding [Local(First) CObject::~CObject, Local(Second) CObject::~CObject, Local(__range1), Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B20
// CHECK:  B17
// CHECK-NEXT: ends unwinding [Local(First) CObject::~CObject, Local(Second) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B20
// CHECK:  B18
// CHECK-NEXT: ends unwinding [Local(First) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B20
  CObject First;
  CObject Second;
  for (CObject Each : fg_Range())
    fg_Throw();
}

// N4: an extended temporary of a trivially destructible aggregate ends with
// the scope, in the same set as the locals.
struct CPlainAggregate {
  int *m_pValue;
};
void fg_N4() {
// CHECK-LABEL: root fg_N4 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(Before) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Local(Before)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(m_pValue) [null]  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: store bind Local(Extended) [&Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: decl Local(Extended)  ;{{.*}}
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Local(Before) CObject::~CObject, Local(Extended), Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: ends unwinding [Local(Before) CObject::~CObject, Local(Extended), Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
  CObject Before;
  const CPlainAggregate &Extended = CPlainAggregate{nullptr};
  fg_Throw();
}

// N5: `[*this]` in a lambda called in place acts on the copy.
struct CN5 {
  int m_Value;
  void f_Copy() {
// CHECK-LABEL: root CN5::f_Copy function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr).Field(this) CN5::CN5 [&This]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: store assign Temporary#1(MaterializeTemporaryExpr).Field(this).Field(m_Value) [num]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: %1 = load This.Field(m_Value)  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5
// CHECK-LABEL: root CN5::CN5 function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(#param0)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(#param0).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: store init This.Field(m_Value) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B2
    [*this]() mutable { m_Value = 2; }();
    fg_Use(m_Value);
  }
};

// N6: a base that occurs twice keeps its path; one that occurs once is
// folded.
struct CBase {
  int *m_pValue;
};
struct CLeft : CBase {};
struct CRight : CBase {};
struct CTwice : CLeft, CRight {};
struct COnce : CLeft {};
void fg_N6(CTwice _Twice, COnce _Once, int *_pA, int *_pB) {
// CHECK-LABEL: root fg_N6 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Twice) _Twice  ;{{.*}}
// CHECK-NEXT: decl Local(_Twice)  ;{{.*}}
// CHECK-NEXT: param Local(_Once) _Once  ;{{.*}}
// CHECK-NEXT: decl Local(_Once)  ;{{.*}}
// CHECK-NEXT: param Local(_pA) _pA  ;{{.*}}
// CHECK-NEXT: decl Local(_pA)  ;{{.*}}
// CHECK-NEXT: param Local(_pB) _pB  ;{{.*}}
// CHECK-NEXT: decl Local(_pB)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_pA)  ;{{.*}}
// CHECK-NEXT: store assign Local(_Twice).Base(CLeft).Base(CBase).Field(m_pValue) [%1]  ;{{.*}}
// CHECK-NEXT: %2 = load Local(_pB)  ;{{.*}}
// CHECK-NEXT: store assign Local(_Twice).Base(CRight).Base(CBase).Field(m_pValue) [%2]  ;{{.*}}
// CHECK-NEXT: %3 = load Local(_pA)  ;{{.*}}
// CHECK-NEXT: store assign Local(_Once).Field(m_pValue) [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  _Twice.CLeft::m_pValue = _pA;
  _Twice.CRight::m_pValue = _pB;
  _Once.m_pValue = _pA;
}

// N7: a default's temporaries are its root's, made once at the use: on
// every way, or "if made" of one made in a conditional.
void fg_Default(const CObject & = CObject(7));
void fg_ConditionalDefault(int = fg_Condition() ? CObject(1).m_Value : 0);
void fg_N7() {
// CHECK-LABEL: root fg_N7 function
// CHECK-NEXT: context 1 default-argument in 0
// CHECK-NEXT: context 2 default-argument in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = default  throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B9
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = addr %1  ;{{.*}}
// CHECK-NEXT: call direct fg_Default [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B7
// CHECK:  B3
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: %3 = default  throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B4 !B9
// CHECK:  B4
// CHECK-NEXT: decl Temporary#2(MaterializeTemporaryExpr)  ;{{.*}} ctx 2
// CHECK-NEXT: call direct fg_ConditionalDefault [%3] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B6
// CHECK:  B5
// CHECK-NEXT: ends [maybe Temporary#2(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B6
// CHECK-NEXT: ends unwinding [Temporary#2(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B7
// CHECK-NEXT: ends unwinding [Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK-LABEL: root fg_Default(#param0) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: decl kept Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ret [&Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK-LABEL: root fg_ConditionalDefault(#param0) default-argument
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct fg_Condition throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B8
// CHECK:  B2
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: branch %2 -> B3 B5
// CHECK:  B3
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B8
// CHECK:  B4
// CHECK-NEXT: decl kept Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %4 = load Temporary#1(MaterializeTemporaryExpr).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %3 = move [%4]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B5
// CHECK-NEXT: %3 = move [num]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B7
  fg_Default();
  fg_ConditionalDefault();
}

// N8: an exception object whose handler is left by another exception ends
// on that way; a rethrow doesn't end it.
void fg_N8() {
// CHECK-LABEL: root fg_N8 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Exception#1(CXXThrowExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: decl Exception#1(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#1(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B3
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4
// CHECK:  B4
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B6
// CHECK:  B5
// CHECK-NEXT: ends [maybe Exception#1(CXXThrowExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B6
// CHECK-NEXT: ends unwinding [maybe Exception#1(CXXThrowExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B8
  try {
    throw CObject();
  } catch (...) {
    fg_Throw();
  }
}

// N9: the landing ends the parts of an object under construction of any
// storage, and the argument objects made before what throws.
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
CPair g_Pair{CObject(1), CObject(2)};
// CHECK-LABEL: root g_Pair initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Global(g_Pair).Field(m_First) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B7
// CHECK:  B2
// CHECK-NEXT: decl Global(g_Pair).Field(m_First)  ;{{.*}}
// CHECK-NEXT: construct Global(g_Pair).Field(m_Second) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: decl Global(g_Pair).Field(m_Second)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: decl kept Global(g_Pair)  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B5
// CHECK-NEXT: ends unwinding [Global(g_Pair).Field(m_First) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B7
void fg_Arguments(CObject, CObject);
CPair *fg_N9() {
// CHECK-LABEL: root fg_N9 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(CXXFunctionalCastExpr) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B13
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(CXXFunctionalCastExpr)  ;{{.*}}
// CHECK-NEXT: construct Temporary#2(CXXFunctionalCastExpr) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B11
// CHECK:  B3
// CHECK-NEXT: decl Temporary#2(CXXFunctionalCastExpr)  ;{{.*}}
// CHECK-NEXT: call direct fg_Arguments [obj Temporary#1(CXXFunctionalCastExpr), obj Temporary#2(CXXFunctionalCastExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B10
// CHECK:  B4
// CHECK-NEXT: ends [Temporary#1(CXXFunctionalCastExpr) CObject::~CObject, Temporary#2(CXXFunctionalCastExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: %1 = call language operator new [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B13
// CHECK:  B5
// CHECK-NEXT: construct Heap#3(CXXNewExpr).Field(m_First) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B9
// CHECK:  B6
// CHECK-NEXT: decl Heap#3(CXXNewExpr).Field(m_First)  ;{{.*}}
// CHECK-NEXT: construct Heap#3(CXXNewExpr).Field(m_Second) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B7 !B8
// CHECK:  B7
// CHECK-NEXT: decl Heap#3(CXXNewExpr).Field(m_Second)  ;{{.*}}
// CHECK-NEXT: decl kept Heap#3(CXXNewExpr)  ;{{.*}}
// CHECK-NEXT: ret [&Heap#3(CXXNewExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B12
// CHECK:  B8
// CHECK-NEXT: ends unwinding [Heap#3(CXXNewExpr).Field(m_First) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: call language operator delete [%1, num]  ;{{.*}}
// CHECK-NEXT: goto -> B13
// CHECK:  B9
// CHECK-NEXT: call language operator delete [%1, num]  ;{{.*}}
// CHECK-NEXT: goto -> B13
// CHECK:  B10
// CHECK-NEXT: ends unwinding [Temporary#1(CXXFunctionalCastExpr) CObject::~CObject, Temporary#2(CXXFunctionalCastExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B13
// CHECK:  B11
// CHECK-NEXT: ends unwinding [Temporary#1(CXXFunctionalCastExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B13
  fg_Arguments(CObject(1), CObject(2));
  return new CPair{CObject(1), CObject(2)};
}

// N10: a `new` initialization that throws deallocates with the placement
// arguments, a `delete` with the size and alignment numbers.
struct alignas(64) CAligned {
  CAligned();
  ~CAligned();
};
void operator delete(void *, size_t) noexcept;
void fg_N10(void *_pWhere, CAligned *_pAligned) {
// CHECK-LABEL: root fg_N10 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_pWhere) _pWhere  ;{{.*}}
// CHECK-NEXT: decl Local(_pWhere)  ;{{.*}}
// CHECK-NEXT: param Local(_pAligned) _pAligned  ;{{.*}}
// CHECK-NEXT: decl Local(_pAligned)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_pWhere)  ;{{.*}}
// CHECK-NEXT: %2 = call language operator new [num, %1]  ;{{.*}}
// CHECK-NEXT: %3 = deref %1  ;{{.*}}
// CHECK-NEXT: construct %3 CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: %4 = load Local(_pAligned)  ;{{.*}}
// CHECK-NEXT: %5 = deref %4  ;{{.*}}
// CHECK-NEXT: ends [%5 CAligned::~CAligned]  ;{{.*}}
// CHECK-NEXT: %6 = deref %4  ;{{.*}}
// CHECK-NEXT: endlife %6  ;{{.*}}
// CHECK-NEXT: call language operator delete [%4, num, num]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: call language operator delete [%2, %1]  ;{{.*}}
// CHECK-NEXT: goto -> B5
  new (_pWhere) CObject(1);
  delete _pAligned;
}

// N11: an explicit destructor call ends the object, a reconstruction makes
// it again; the local still ends with its scope.
void fg_N11() {
// CHECK-LABEL: root fg_N11 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(Local) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B8
// CHECK:  B2
// CHECK-NEXT: decl Local(Local)  ;{{.*}}
// CHECK-NEXT: call direct CObject::~CObject [Local(Local)]  ;{{.*}}
// CHECK-NEXT: endlife Local(Local)  ;{{.*}}
// CHECK-NEXT: %1 = ptr bits [&Local(Local)]  ;{{.*}}
// CHECK-NEXT: %2 = call language operator new [num, %1]  ;{{.*}}
// CHECK-NEXT: %3 = deref %1  ;{{.*}}
// CHECK-NEXT: construct %3 CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5
// CHECK:  B4
// CHECK-NEXT: ends [Local(Local) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B5
// CHECK-NEXT: ends unwinding [Local(Local) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: call language operator delete [%2, %1]  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B6
// CHECK-NEXT: ends unwinding [Local(Local) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: call language operator delete [%2, %1]  ;{{.*}}
// CHECK-NEXT: goto -> B8
  CObject Local;
  Local.~CObject();
  new (&Local) CObject;
  fg_Throw();
}

// N12: a temporary a static variable extends is never ended by the root.
void fg_N12() {
// CHECK-LABEL: root fg_N12 function
// CHECK-NEXT: context 1 static-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: once Global(Extended) -> B2 B5
// CHECK:  B2
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject [num] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3 !B7
// CHECK:  B3
// CHECK-NEXT: decl kept Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: store bind Global(Extended) [&Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: decl kept Global(Extended)  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B7
  static const CObject &Extended = CObject(1);
  fg_Throw();
}

// N13: a tuple-like binding whose `get` returns by value: the holding
// variable is that object.
namespace std {
template <class t_CType> struct tuple_size;
template <size_t t_Index, class t_CType> struct tuple_element;
} // namespace std
struct CTuple {
  CObject m_Value;
  template <size_t t_Index> CObject get() const { return m_Value; }
// CHECK-LABEL: root CTuple::get<instantiation> function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct ReturnSlot CObject::CObject [&This.Field(m_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [obj ReturnSlot]  ;{{.*}}
// CHECK-NEXT: goto -> B3
};
template <> struct std::tuple_size<CTuple> {
  static constexpr size_t value = 1;
// CHECK-LABEL: root std::tuple_size<CTuple>::value initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = compute [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: store init Global(value) [%1]  ;{{.*}}
// CHECK-NEXT: decl kept Global(value)  ;{{.*}}
// CHECK-NEXT: goto -> B3
};
template <> struct std::tuple_element<0, CTuple> {
  using type = CObject;
};
void fg_N13(CTuple &_Tuple) {
// CHECK-LABEL: root fg_N13 function
// CHECK-NEXT: context 1 binding in 0
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(_Tuple) _Tuple  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store bind Local([Value]) [&ParamReferent(_Tuple)]  ;{{.*}}
// CHECK-NEXT: decl Local([Value])  ;{{.*}}
// CHECK-NEXT: %1 = load Local([Value])  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: call direct CTuple::get [%2] -> Local(Value) throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B7
// CHECK:  B2
// CHECK-NEXT: decl Local(Value)  ;{{.*}}
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: %3 = load Local(Value).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%3] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5
// CHECK:  B4
// CHECK-NEXT: ends [Local(Value) CObject::~CObject, Local([Value])]  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B5
// CHECK-NEXT: ends unwinding [Local(Value) CObject::~CObject, Local([Value])]  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B6
// CHECK-NEXT: ends unwinding [Local(Value) CObject::~CObject, Local([Value])]  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B7
// CHECK-NEXT: ends unwinding [Local([Value])]  ;{{.*}}
// CHECK-NEXT: goto -> B9
  auto &[Value] = _Tuple;
  fg_Throw();
  fg_Use(Value.m_Value);
}

// N14: a destructor that can throw gives its `ends` an exceptional edge, in a
// `delete` (which still deallocates) and in a destructor's members.
struct CThrowingDestructor {
  ~CThrowingDestructor() noexcept(false);
};
struct CHolder {
  CThrowingDestructor m_Member;
  CObject m_Other;
  ~CHolder();
};
CHolder::~CHolder() {}
// CHECK-LABEL: root CHolder::~CHolder function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ends [This.Field(m_Member) CThrowingDestructor::~CThrowingDestructor, This.Field(m_Other) CObject::~CObject] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B2
// CHECK:  B2
// CHECK-NEXT: ends unwinding [maybe This.Field(m_Member) CThrowingDestructor::~CThrowingDestructor, maybe This.Field(m_Other) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B4
void fg_N14(CThrowingDestructor *_pObject) { delete _pObject; }
// CHECK-LABEL: root fg_N14 function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_pObject) _pObject  ;{{.*}}
// CHECK-NEXT: decl Local(_pObject)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_pObject)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: ends [%2 CThrowingDestructor::~CThrowingDestructor] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: %3 = deref %1  ;{{.*}}
// CHECK-NEXT: endlife %3  ;{{.*}}
// CHECK-NEXT: call language operator delete [%1, num]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: call language operator delete [%1, num]  ;{{.*}}
// CHECK-NEXT: goto -> B5

// N15: a `return` in a destructor's function-try-block handler returns;
// reaching its end rethrows.
struct CN15 {
  CObject m_Member;
  ~CN15() try { fg_Throw(); } catch (...) {
// CHECK-LABEL: root CN15::~CN15 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [This.Field(m_Member) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B3
// CHECK-NEXT: ends unwinding [This.Field(m_Member) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: dispatch -> B5
// CHECK:  B5
// CHECK-NEXT: %1 = call direct fg_Condition throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B10
// CHECK:  B6
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: branch %2 -> B7 B8
// CHECK:  B7
// CHECK-NEXT: ret  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B8
// CHECK-NEXT: throw throws  ;{{.*}}
// CHECK-NEXT: goto -> !B10
    if (fg_Condition())
      return;
  }
};

// N16: a global's initializer stores, then ends its temporaries.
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
// CHECK-NEXT: decl kept Global(g_pFromTemporary)  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: ends unwinding [Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B6

// N17: built-in compound assignment evaluates its right operand first.
int &fg_Left();
int fg_Right();
void fg_N17() { fg_Left() += fg_Right(); }
// CHECK-LABEL: root fg_N17 function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct fg_Right throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: %2 = call direct fg_Left throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: %3 = load %2  ;{{.*}}
// CHECK-NEXT: %4 = compute [%3, %1]  ;{{.*}}
// CHECK-NEXT: store assign %2 [%4]  ;{{.*}}
// CHECK-NEXT: goto -> B4

// N18: reference casts that remove const say `unconst`; a dynamic cast of a
// pointer reads the object; a cleanup function runs on every way out; a
// backward goto out of a statement expression ends its temporaries; a catch
// parameter's copy that throws terminates; a block literal's object is made;
// a consteval function is no root; a subscript of an array member leaves no
// decay.
struct CPolymorphic {
  int m_Value;
  int m_Array[4];
  virtual ~CPolymorphic();
};
void fg_UnconstReference(const CPolymorphic &_Object) {
// CHECK-LABEL: root fg_UnconstReference function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(_Object) _Object  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = ptr unconst [&ParamReferent(_Object)]  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = field %2 m_Value  ;{{.*}}
// CHECK-NEXT: store assign %3 [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  const_cast<CPolymorphic &>(_Object).m_Value = 4;
}
void *fg_DynamicCast(CPolymorphic *_pObject) {
// CHECK-LABEL: root fg_DynamicCast function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_pObject) _pObject  ;{{.*}}
// CHECK-NEXT: decl Local(_pObject)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_pObject)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = load %2  ;{{.*}}
// CHECK-NEXT: %4 = ptr derived [%1]  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  return dynamic_cast<void *>(_pObject);
}
void fg_Cleanup(int *);
void fg_CleanupFunction() {
// CHECK-LABEL: root fg_CleanupFunction function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(Value) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(Value)  ;{{.*}}
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: %1 = call language fg_Cleanup [&Local(Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Local(Value)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B4
// CHECK-NEXT: ends unwinding [Local(Value)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B5
// CHECK-NEXT: call language fg_Cleanup [&Local(Value)]  ;{{.*}}
// CHECK-NEXT: ends unwinding [Local(Value)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
  int Value __attribute__((cleanup(fg_Cleanup))) = 1;
  fg_Throw();
}
void fg_GotoOutOfStatementExpression() {
// CHECK-LABEL: root fg_GotoOutOfStatementExpression function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Temporary#1(MaterializeTemporaryExpr) CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B10
// CHECK:  B2
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %1 = call direct fg_Condition throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B8
// CHECK:  B3
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: branch %2 -> B4 B5
// CHECK:  B4
// CHECK-NEXT: ends [maybe Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B5
// CHECK-NEXT: call direct fg_Use [&Temporary#1(MaterializeTemporaryExpr), num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B7
// CHECK:  B6
// CHECK-NEXT: ends [Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B7
// CHECK-NEXT: ends unwinding [Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B10
// CHECK:  B8
// CHECK-NEXT: ends unwinding [Temporary#1(MaterializeTemporaryExpr) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B10
Again:
  fg_Use(CObject(), ({
           if (fg_Condition())
             goto Again;
           0;
         }));
}
void fg_CatchCopy() {
// CHECK-LABEL: root fg_CatchCopy function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B2
// CHECK:  B2
// CHECK-NEXT: dispatch -> B3 !B7
// CHECK:  B3
// CHECK-NEXT: catchparam Local(Caught)  ;{{.*}}
// CHECK-NEXT: construct Local(Caught) CObject::CObject [unknown]  ;{{.*}}
// CHECK-NEXT: decl Local(Caught)  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [&Local(Caught)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5
// CHECK:  B4
// CHECK-NEXT: ends [Local(Caught) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B5
// CHECK-NEXT: ends unwinding [Local(Caught) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B7
  try {
    fg_Throw();
  } catch (CObject Caught) {
    fg_Use(Caught);
  }
}
void fg_Block(void (^)(void));
void fg_BlockLiteral(int _Value) { fg_Block(^{ fg_Use(_Value); }); }
// CHECK-LABEL: root fg_BlockLiteral function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(BlockExpr).Field(_Value) [%1]  ;{{.*}}
// CHECK-NEXT: mkclosure leaves Temporary#1(BlockExpr) <block>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(BlockExpr)  ;{{.*}}
// CHECK-NEXT: call direct fg_Block [&Temporary#1(BlockExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Temporary#1(BlockExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: ends unwinding [Temporary#1(BlockExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK-LABEL: root <block> block
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load This.Field(_Value)  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
consteval int fg_Consteval(int _Value) { return _Value + 1; }
int fg_Subscript(CPolymorphic *_pObject, int _Index) {
// CHECK-LABEL: root fg_Subscript function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_pObject) _pObject  ;{{.*}}
// CHECK-NEXT: decl Local(_pObject)  ;{{.*}}
// CHECK-NEXT: param Local(_Index) _Index  ;{{.*}}
// CHECK-NEXT: decl Local(_Index)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_pObject)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(_Index)  ;{{.*}}
// CHECK-NEXT: %3 = ptradd [%1, %2]  ;{{.*}}
// CHECK-NEXT: %4 = deref %3  ;{{.*}}
// CHECK-NEXT: %5 = field %4 m_Array  ;{{.*}}
// CHECK-NEXT: %6 = elem %5 2  ;{{.*}}
// CHECK-NEXT: %7 = load %6  ;{{.*}}
// CHECK-NEXT: ret [%7]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  return _pObject[_Index].m_Array[2];
}

// §5: captures are made in the closure's member order; an array's filler
// and its loop are one evaluation, the elements made before a throw ended
// "if made".
void fg_Captures() {
// CHECK-LABEL: root fg_Captures function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct fg_Right throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B7
// CHECK:  B2
// CHECK-NEXT: store init Local(Lambda).Field(First) [%1]  ;{{.*}}
// CHECK-NEXT: %2 = call direct fg_Right throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B7
// CHECK:  B3
// CHECK-NEXT: store init Local(Lambda).Field(Second) [%2]  ;{{.*}}
// CHECK-NEXT: mkclosure leaves Local(Lambda) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Local(Lambda)  ;{{.*}}
// CHECK-NEXT: call direct fg_Captures()::(lambda)::operator() [Local(Lambda)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5
// CHECK:  B4
// CHECK-NEXT: ends [Local(Lambda)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B5
// CHECK-NEXT: ends unwinding [Local(Lambda)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
  auto Lambda = [First = fg_Right(), Second = fg_Right()] {
// CHECK-LABEL: root fg_Captures()::(lambda)::operator() lambda
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load This.Field(First)  ;{{.*}}
// CHECK-NEXT: %2 = load This.Field(Second)  ;{{.*}}
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%3] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
    fg_Use(First + Second);
  };
  Lambda();
}
void fg_Filler() {
// CHECK-LABEL: root fg_Filler function
// CHECK-NEXT: context 1 filler in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(Array).Elem(0) CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B9
// CHECK:  B2
// CHECK-NEXT: decl Local(Array).Elem(0)  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: construct Local(Array).Elem(*) CObject::CObject throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B4 !B7
// CHECK:  B4
// CHECK-NEXT: decl Local(Array)  ;{{.*}}
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B6
// CHECK:  B5
// CHECK-NEXT: ends [Local(Array) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B6
// CHECK-NEXT: ends unwinding [Local(Array) CObject::~CObject]  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B7
// CHECK-NEXT: ends unwinding [Local(Array).Elem(0) CObject::~CObject, maybe Local(Array).Elem(*) CObject::~CObject]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B9
  CObject Array[3] = {CObject(1)};
  fg_Throw();
}

