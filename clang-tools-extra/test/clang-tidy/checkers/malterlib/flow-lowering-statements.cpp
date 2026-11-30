// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope

// What the CFG doesn't give of statements: a static local's initializer once,
// `if consteval`, an assumption, the holding variables of a tuple-like
// binding and the binding's expression per use, the parameters' lifetimes, a
// jump past a declaration, a handler's parameter (LOWERING.md §5.7-§5.10).
struct CObject {
  CObject(int _Value);
  ~CObject();
  int m_Value;
};
struct CTuple {
  template <unsigned long t_Index> int &get();
};
namespace std {
template <typename t_CType> struct tuple_size;
template <unsigned long t_Index, typename t_CType> struct tuple_element;
} // namespace std
template <> struct std::tuple_size<CTuple> {
  static constexpr unsigned long value = 2;
// CHECK-LABEL: root std::tuple_size<CTuple>::value initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = compute [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: store init Global(value) [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B3
};
template <unsigned long t_Index> struct std::tuple_element<t_Index, CTuple> {
  using type = int &;
};
int g_Value;
int fg_Make();

// A static local's initializer runs once.
int fg_Static() {
// CHECK-LABEL: root fg_Static function
// CHECK-NEXT: context 1 static-initializer in 0
// CHECK-NEXT: context 2 static-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: once Global(s_Value) -> B2 B4
// CHECK:  B2
// CHECK-NEXT: %1 = call direct fg_Make throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3 !B9
// CHECK:  B3
// CHECK-NEXT: store init Global(s_Value) [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: once Global(s_Object) -> B5 B7
// CHECK:  B5
// CHECK-NEXT: %2 = call direct fg_Make throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B6 !B9
// CHECK:  B6
// CHECK-NEXT: construct Global(s_Object) CObject::CObject [%2] throws  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B7 !B9
// CHECK:  B7
// CHECK-NEXT: %3 = load Global(s_Value)  ;{{.*}}
// CHECK-NEXT: %4 = load Global(s_Object).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %5 = compute [%3, %4]  ;{{.*}}
// CHECK-NEXT: ret [%5]  ;{{.*}}
// CHECK-NEXT: goto -> B8
  static int s_Value = fg_Make();
  static CObject s_Object(fg_Make());
  return s_Value + s_Object.m_Value;
}

// `if consteval`: only what runs at run time; an assumption isn't evaluated.
int fg_Consteval(int _Value) {
// CHECK-LABEL: root fg_Consteval function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  [[assume(_Value > fg_Make())]];
  if consteval {
    return 1;
  } else {
    return _Value;
  }
}

// The holding variables of a tuple-like binding, from `get`; a name of a
// binding, its binding expression where it is used.
int fg_Bindings(CTuple &_Tuple) {
// CHECK-LABEL: root fg_Bindings function
// CHECK-NEXT: context 1 binding in 0
// CHECK-NEXT: context 2 binding in 0
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(_Tuple) _Tuple  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store bind Local([First,Second]) [&ParamReferent(_Tuple)]  ;{{.*}}
// CHECK-NEXT: decl Local([First,Second])  ;{{.*}}
// CHECK-NEXT: %1 = load Local([First,Second])  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = call direct CTuple::get [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B9
// CHECK:  B2
// CHECK-NEXT: %4 = addr %3  ;{{.*}}
// CHECK-NEXT: store bind Local(First) [%4]  ;{{.*}}
// CHECK-NEXT: decl Local(First)  ;{{.*}}
// CHECK-NEXT: %5 = load Local([First,Second])  ;{{.*}}
// CHECK-NEXT: %6 = deref %5  ;{{.*}}
// CHECK-NEXT: %7 = call direct CTuple::get [%6] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B8
// CHECK:  B3
// CHECK-NEXT: %8 = addr %7  ;{{.*}}
// CHECK-NEXT: store bind Local(Second) [%8]  ;{{.*}}
// CHECK-NEXT: decl Local(Second)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: %9 = load Local(First)  ;{{.*}} ctx 1
// CHECK-NEXT: %10 = deref %9  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: %11 = load %10  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: %12 = load Local(Second)  ;{{.*}} ctx 2
// CHECK-NEXT: %13 = deref %12  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: %14 = load %13  ;{{.*}}
// CHECK-NEXT: %15 = compute [%11, %14]  ;{{.*}}
// CHECK-NEXT: ret [%15]  ;{{.*}}
// CHECK-NEXT: scopeend Local(Second)  ;{{.*}}
// CHECK-NEXT: scopeend Local(First)  ;{{.*}}
// CHECK-NEXT: scopeend Local([First,Second])  ;{{.*}}
// CHECK-NEXT: goto -> B10
// CHECK:  B8
// CHECK-NEXT: scopeend Local(First)  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: scopeend Local([First,Second])  ;{{.*}}
// CHECK-NEXT: goto -> B11
  auto &[First, Second] = _Tuple;
  return First + Second;
}

// The parameters at entry, their ends at the exits; a local whose
// declaration a jump skips holds nothing there, its scope ends all the same.
int fg_Jump(int _Value, int &_Reference) {
// CHECK-LABEL: root fg_Jump function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: param ParamReferent(_Reference) _Reference  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: branch %2 -> B3 B2
// CHECK:  B2
// CHECK-NEXT: decl Local(Local)  ;{{.*}}
// CHECK-NEXT: %3 = load ParamReferent(_Reference)  ;{{.*}}
// CHECK-NEXT: store assign Local(Local) [%3]  ;{{.*}}
// CHECK-NEXT: %4 = load Local(Local)  ;{{.*}}
// CHECK-NEXT: store assign Local(_Value) [%4]  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: %5 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: %6 = compute [%5, num]  ;{{.*}}
// CHECK-NEXT: store assign Local(_Value) [%6]  ;{{.*}}
// CHECK-NEXT: scopeend Local(Local)  ;{{.*}}
// CHECK-NEXT: %7 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: ret [%7]  ;{{.*}}
// CHECK-NEXT: goto -> B4
  if (_Value)
    goto Skip;
  {
    int Local;
    Local = _Reference;
    _Value = Local;
  Skip:
    _Value += 1;
  }
  return _Value;
}

// The parameter of a handler.
void fg_Throw();
int fg_Handler() {
// CHECK-LABEL: root fg_Handler function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4 !B6
// CHECK:  B4
// CHECK-NEXT: catchparam Local(Error)  ;{{.*}}
// CHECK-NEXT: decl Local(Error)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(Error)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = field %2 m_Value  ;{{.*}}
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: scopeend Local(Error)  ;{{.*}}
// CHECK-NEXT: goto -> B5
  try {
    fg_Throw();
  } catch (CObject &Error) {
    return Error.m_Value;
  }
  return 0;
}

// A range-based `for`: the begin iterator made before the end one.
struct CRange {
  int *begin();
  int *end();
};
int fg_Range(CRange &_Range) {
// CHECK-LABEL: root fg_Range function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(_Range) _Range  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(Sum) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(Sum)  ;{{.*}}
// CHECK-NEXT: store bind Local(__range1) [&ParamReferent(_Range)]  ;{{.*}}
// CHECK-NEXT: decl Local(__range1)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(__range1)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = call language CRange::begin [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B10
// CHECK:  B2
// CHECK-NEXT: store init Local(__begin1) [%3]  ;{{.*}}
// CHECK-NEXT: decl Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %4 = load Local(__range1)  ;{{.*}}
// CHECK-NEXT: %5 = deref %4  ;{{.*}}
// CHECK-NEXT: %6 = call language CRange::end [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B8
// CHECK:  B3
// CHECK-NEXT: store init Local(__end1) [%6]  ;{{.*}}
// CHECK-NEXT: decl Local(__end1)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: %7 = load Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %8 = load Local(__end1)  ;{{.*}}
// CHECK-NEXT: %9 = compute ne [%7, %8]  ;{{.*}}
// CHECK-NEXT: branch %9 -> B5 B7
// CHECK:  B5
// CHECK-NEXT: %11 = load Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %12 = deref %11  ;{{.*}}
// CHECK-NEXT: %13 = load %12  ;{{.*}}
// CHECK-NEXT: store init Local(Value) [%13]  ;{{.*}}
// CHECK-NEXT: decl Local(Value)  ;{{.*}}
// CHECK-NEXT: %14 = load Local(Value)  ;{{.*}}
// CHECK-NEXT: %15 = load Local(Sum)  ;{{.*}}
// CHECK-NEXT: %16 = compute [%15, %14]  ;{{.*}}
// CHECK-NEXT: store assign Local(Sum) [%16]  ;{{.*}}
// CHECK-NEXT: scopeend Local(Value)  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: %17 = load Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %18 = ptradd [%17, num]  ;{{.*}}
// CHECK-NEXT: store assign Local(__begin1) [%18]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B7
// CHECK-NEXT: scopeend Local(__end1)  ;{{.*}}
// CHECK-NEXT: scopeend Local(__begin1)  ;{{.*}}
// CHECK-NEXT: scopeend Local(__range1)  ;{{.*}}
// CHECK-NEXT: %10 = load Local(Sum)  ;{{.*}}
// CHECK-NEXT: ret [%10]  ;{{.*}}
// CHECK-NEXT: scopeend Local(Sum)  ;{{.*}}
// CHECK-NEXT: goto -> B12
// CHECK:  B8
// CHECK-NEXT: scopeend Local(__range1)  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: scopeend Local(__begin1)  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B10
// CHECK-NEXT: scopeend Local(__range1)  ;{{.*}}
// CHECK-NEXT: goto -> B11
// CHECK:  B11
// CHECK-NEXT: scopeend Local(Sum)  ;{{.*}}
// CHECK-NEXT: goto -> B13
  int Sum = 0;
  for (int Value : _Range)
    Sum += Value;
  return Sum;
}

// A member function of a local class of a lambda in a template's signature
// is a pattern, not a root.
template <typename t_CType> auto fg_Trailing() -> decltype([] { struct CStorage { t_CType const &f_Get() const { return *reinterpret_cast<t_CType const *>(m_Bytes); } alignas(t_CType) unsigned char m_Bytes[sizeof(t_CType)]; }; return CStorage{}; }());

