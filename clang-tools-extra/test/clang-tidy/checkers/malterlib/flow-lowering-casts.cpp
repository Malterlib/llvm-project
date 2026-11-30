// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope
// The cast table (LOWERING.md §9, Assignment 11): a place seen through
// another type is `ptr bits` of its address (the pass takes the object);
// steps and qualifications keep the place; an address-space cast refuses the
// root.
struct SPair {
  int *m_p;
  int *m_q;
};
struct CBase {
  int *m_p;
};
struct CDerived : CBase {
  int m_n;
};
int g_Static;
void fg_Use(const void *);
void fg_GlvalueReinterpret() {
// CHECK-LABEL: root fg_GlvalueReinterpret function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(s).Field(m_p) [null]  ;{{.*}}
// CHECK-NEXT: store init Local(s).Field(m_q) [null]  ;{{.*}}
// CHECK-NEXT: decl Local(s)  ;{{.*}}
// CHECK-NEXT: %1 = ptr bits [&Local(s)]  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: store assign %2 [&Global(g_Static)]  ;{{.*}}
// CHECK-NEXT: %3 = load Local(s).Field(m_q)  ;{{.*}}
// CHECK-NEXT: %4 = ptr bits [%3]  ;{{.*}}
// CHECK-NEXT: %5 = ptr const [%4]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(s)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Local(s)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
  SPair s{};
  reinterpret_cast<int *&>(s) = &g_Static;
  fg_Use(s.m_q);
}
void fg_CStyleReference() {
// CHECK-LABEL: root fg_CStyleReference function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(s).Field(m_p) [null]  ;{{.*}}
// CHECK-NEXT: store init Local(s).Field(m_q) [null]  ;{{.*}}
// CHECK-NEXT: decl Local(s)  ;{{.*}}
// CHECK-NEXT: %1 = ptr bits [&Local(s)]  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: store assign %2 [&Global(g_Static)]  ;{{.*}}
// CHECK-NEXT: %3 = load Local(s).Field(m_q)  ;{{.*}}
// CHECK-NEXT: %4 = ptr bits [%3]  ;{{.*}}
// CHECK-NEXT: %5 = ptr const [%4]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(s)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Local(s)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
  SPair s{};
  (int *&)s = &g_Static;
  fg_Use(s.m_q);
}
void fg_PrvalueReinterpret() {
// CHECK-LABEL: root fg_PrvalueReinterpret function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(s).Field(m_p) [null]  ;{{.*}}
// CHECK-NEXT: store init Local(s).Field(m_q) [null]  ;{{.*}}
// CHECK-NEXT: decl Local(s)  ;{{.*}}
// CHECK-NEXT: %1 = ptr bits [&Local(s)]  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: store assign %2 [&Global(g_Static)]  ;{{.*}}
// CHECK-NEXT: %3 = load Local(s).Field(m_q)  ;{{.*}}
// CHECK-NEXT: %4 = ptr bits [%3]  ;{{.*}}
// CHECK-NEXT: %5 = ptr const [%4]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(s)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Local(s)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
  SPair s{};
  *reinterpret_cast<int **>(&s) = &g_Static;
  fg_Use(s.m_q);
}
void fg_Keeps(const int &_Value, CDerived &_Derived) {
// CHECK-LABEL: root fg_Keeps function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(_Value) _Value  ;{{.*}}
// CHECK-NEXT: param ParamReferent(_Derived) _Derived  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = ptr unconst [&ParamReferent(_Value)]  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = addr %2  ;{{.*}}
// CHECK-NEXT: store bind Local(v) [%3]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: %7 = ptr derived CDerived [&ParamReferent(_Derived).Base(CBase)]  ;{{.*}}
// CHECK-NEXT: %8 = deref %7  ;{{.*}}
// CHECK-NEXT: %9 = addr %8  ;{{.*}}
// CHECK-NEXT: store bind Local(d) [%9]  ;{{.*}}
// CHECK-NEXT: decl Local(d)  ;{{.*}}
// CHECK-NEXT: %10 = load Local(v)  ;{{.*}}
// CHECK-NEXT: %11 = deref %10  ;{{.*}}
// CHECK-NEXT: %12 = addr %11  ;{{.*}}
// CHECK-NEXT: %13 = ptr bits [%12]  ;{{.*}}
// CHECK-NEXT: %14 = ptr const [%13]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%14] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: %15 = load Local(d)  ;{{.*}}
// CHECK-NEXT: %16 = deref %15  ;{{.*}}
// CHECK-NEXT: %17 = addr %16  ;{{.*}}
// CHECK-NEXT: %18 = ptr bits [%17]  ;{{.*}}
// CHECK-NEXT: %19 = ptr const [%18]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%19] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: ends [Local(d), Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B4
// CHECK-NEXT: unwound [Local(d), Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B5
// CHECK-NEXT: unwound [Local(d), Local(v)]  ;{{.*}}
// CHECK-NEXT: goto -> B7
  int &v = const_cast<int &>(_Value);
  CBase &b = static_cast<CBase &>(_Derived);
  CDerived &d = static_cast<CDerived &>(b);
  fg_Use(&v);
  fg_Use(&d);
}
void fg_Integers(int *_p) {
// CHECK-LABEL: root fg_Integers function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_p) _p  ;{{.*}}
// CHECK-NEXT: decl Local(_p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_p)  ;{{.*}}
// CHECK-NEXT: %2 = ptr toint [%1]  ;{{.*}}
// CHECK-NEXT: store init Local(n) [%2]  ;{{.*}}
// CHECK-NEXT: decl Local(n)  ;{{.*}}
// CHECK-NEXT: %3 = load Local(n)  ;{{.*}}
// CHECK-NEXT: %4 = ptr fromint [%3]  ;{{.*}}
// CHECK-NEXT: store init Local(q) [%4]  ;{{.*}}
// CHECK-NEXT: decl Local(q)  ;{{.*}}
// CHECK-NEXT: %5 = load Local(q)  ;{{.*}}
// CHECK-NEXT: %6 = ptr bits [%5]  ;{{.*}}
// CHECK-NEXT: %7 = ptr const [%6]  ;{{.*}}
// CHECK-NEXT: call direct fg_Use [%7] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ends [Local(n), Local(q)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: unwound [Local(n), Local(q)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
  long n = reinterpret_cast<long>(_p);
  int *q = reinterpret_cast<int *>(n);
  fg_Use(q);
}
void fg_AddressSpace(int *_p) {
  __attribute__((address_space(1))) int *q =
      (__attribute__((address_space(1))) int *)_p;
// CHECK-LABEL: root fg_AddressSpace refused: an address-space cast
// CHECK-SAME: {{^}} @[[@LINE-2]]:7
  fg_Use((const void *)(long)q);
}

