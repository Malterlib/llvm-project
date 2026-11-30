// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- --target=aarch64-unknown-linux-gnu -std=c++2c -fenable-matrix -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope

// The IR of each class of statement the lowering models (LOWERING.md §9): a
// snippet of each, its dump checked: the instructions, their order and the
// places. Generated from the dump, which was read line by line.
#include "malterlib-concurrency.h"

namespace std {
template <typename t_CElement> class initializer_list {
  const t_CElement *m_pBegin;
  unsigned long m_Size;
};
class type_info {
public:
  virtual ~type_info();
};
} // namespace std

namespace NLow {
using NMib::NConcurrency::TCFuture;
TCFuture<int> fg_Work();
struct CGenerator {
  struct promise_type {
// CHECK-LABEL: root NLow::CGenerator::promise_type::promise_type function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
    CGenerator get_return_object();
    std::suspend_never initial_suspend();
    std::suspend_never final_suspend() noexcept;
    std::suspend_never yield_value(int);
    void return_void();
    void unhandled_exception();
  };
};
struct CValue {
  int m_Value;
  int *m_pValue;
  int &m_rValue;
  static int ms_Shared;
  int f_Get() const;
  int f_Explicit(this CValue const &_Self, int _Value);
  int operator[](int) const;
  bool operator==(CValue const &) const;
  int operator()(int) const;
};
struct CObject {
  CObject();
  CObject(int _Value);
  CObject(CObject const &);
  ~CObject();
  int m_Value;
};
struct CAggregate {
  int *m_pValue;
  int m_Value;
};
struct CDefault {
  int m_Value = 7;
};
struct CBase {
  CBase(int *_pValue);
  virtual ~CBase();
  int m_Base;
};
struct CDerived : CBase {
// CHECK-LABEL: root NLow::CDerived::~CDerived function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: dtor This.Base(CBase) NLow::CBase::~CBase  ;{{.*}}
// CHECK-NEXT: goto -> B2
  using CBase::CBase;
// CHECK-LABEL: root NLow::CDerived::CBase function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(#param0)  ;{{.*}}
// CHECK-NEXT: decl Local(#param0)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(#param0)  ;{{.*}}
// CHECK-NEXT: construct inherited This.Base(CBase) NLow::CBase::CBase [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: initdone This.Base(CBase)  ;{{.*}}
// CHECK-NEXT: goto -> B3
};
struct CPolymorphic {
  virtual ~CPolymorphic();
};
struct CMore : CPolymorphic {};
union CUnion {
  int m_Int;
  float m_Float;
};
int g_Value;
int *g_pValue;
int fg_Take(int *_pValue, int &_Value, int _Copy);
int fg_Read(int *_pValue);
int fg_Variadic(int, ...);
int fg_Print(const char *, ...);
consteval int fg_Constant(int _Value) { return _Value; }
// CHECK-LABEL: root NLow::fg_Constant function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
int operator""_lit(unsigned long long);
template <typename t_CType> concept CIsInt = __is_same(t_CType, int);
typedef float CFloat4 __attribute__((ext_vector_type(4)));
typedef int CInt4 __attribute__((vector_size(16)));
typedef float CMatrix2 __attribute__((matrix_type(2, 2)));
enum class EColor { Red };
} // namespace NLow

using namespace NLow;

// Literals and what gives a number.
namespace N1 { int f() { return 1 + 'c' + true + (int)1.5 + __builtin_LINE(); } }
// CHECK-LABEL: root N1::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = compute [num]  ;{{.*}}
// CHECK-NEXT: %2 = compute [num, %1]  ;{{.*}}
// CHECK-NEXT: %3 = compute [num]  ;{{.*}}
// CHECK-NEXT: %4 = compute [%2, %3]  ;{{.*}}
// CHECK-NEXT: %5 = compute [num]  ;{{.*}}
// CHECK-NEXT: %6 = compute [%4, %5]  ;{{.*}}
// CHECK-NEXT: %7 = compute [%6]  ;{{.*}}
// CHECK-NEXT: %8 = compute [%7, num]  ;{{.*}}
// CHECK-NEXT: %9 = compute [%8]  ;{{.*}}
// CHECK-NEXT: ret [%9]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N2 { int *f() { return nullptr; } }
// CHECK-LABEL: root N2::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [null]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N3 { int *f() { return __null; } }
// CHECK-LABEL: root N3::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [null]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N4 { bool f() { return __is_trivially_copyable(int) && noexcept(fg_Read(nullptr)) && CIsInt<int> && requires { 1; }; } }
// CHECK-LABEL: root N4::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = compute [num, num]  ;{{.*}}
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: %3 = compute [%2]  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N5 { unsigned long f(int n) { return sizeof(int) + alignof(int) + __builtin_offsetof(CAggregate, m_Value) + sizeof(int[n]); } }
// CHECK-LABEL: root N5::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(n) n  ;{{.*}}
// CHECK-NEXT: decl Local(n)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = compute  ;{{.*}}
// CHECK-NEXT: %2 = compute  ;{{.*}}
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: %4 = compute  ;{{.*}}
// CHECK-NEXT: %5 = compute [%3, %4]  ;{{.*}}
// CHECK-NEXT: %6 = load Local(n)  ;{{.*}}
// CHECK-NEXT: %7 = compute [%6]  ;{{.*}}
// CHECK-NEXT: %8 = compute [%5, %7]  ;{{.*}}
// CHECK-NEXT: ret [%8]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N6 { template <typename... t_CTypes> unsigned long f() { return sizeof...(t_CTypes); } unsigned long g() { return f<int, int>(); } }
// CHECK-LABEL: root N6::f<instantiation> function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root N6::g function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct N6::f throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B3
namespace N7 { void *f() { Label: return &&Label; } }
// CHECK-LABEL: root N7::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N8 { _Complex float f() { return 1.0if; } }
// CHECK-LABEL: root N8::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = compute [num]  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N9 { int f() { return __array_rank(int[2]) + __is_lvalue_expr(g_Value); } }
// CHECK-LABEL: root N9::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = compute [num]  ;{{.*}}
// CHECK-NEXT: %2 = compute [num, %1]  ;{{.*}}
// CHECK-NEXT: %3 = compute [%2]  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// Static data.
namespace N10 { const char *f() { return "text"; } }
// CHECK-LABEL: root N10::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [&StaticLiteral(StringLiteral).Elem(0)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N11 { const char *f() { return __func__; } }
// CHECK-LABEL: root N11::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [&StaticLiteral(PredefinedExpr).Elem(0)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N12 { const std::type_info &f(CPolymorphic &p) { return typeid(p); } }
// CHECK-LABEL: root N12::f function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(p) p  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(p)  ;{{.*}}
// CHECK-NEXT: ret [&StaticLiteral(CXXTypeidExpr)]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// Names and members.
namespace N13 { int f(int x, int &r, int *p) { int l = x; int &lr = l; return x + r + *p + l + lr + g_Value + CValue::ms_Shared + (int)EColor::Red; } }
// CHECK-LABEL: root N13::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: param ParamReferent(r) r  ;{{.*}}
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(l) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(l)  ;{{.*}}
// CHECK-NEXT: store bind Local(lr) [&Local(l)]  ;{{.*}}
// CHECK-NEXT: decl Local(lr)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %3 = load ParamReferent(r)  ;{{.*}}
// CHECK-NEXT: %4 = compute [%2, %3]  ;{{.*}}
// CHECK-NEXT: %5 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %6 = deref %5  ;{{.*}}
// CHECK-NEXT: %7 = load %6  ;{{.*}}
// CHECK-NEXT: %8 = compute [%4, %7]  ;{{.*}}
// CHECK-NEXT: %9 = load Local(l)  ;{{.*}}
// CHECK-NEXT: %10 = compute [%8, %9]  ;{{.*}}
// CHECK-NEXT: %11 = load Local(lr)  ;{{.*}}
// CHECK-NEXT: %12 = deref %11  ;{{.*}}
// CHECK-NEXT: %13 = load %12  ;{{.*}}
// CHECK-NEXT: %14 = compute [%10, %13]  ;{{.*}}
// CHECK-NEXT: %15 = load Global(g_Value)  ;{{.*}}
// CHECK-NEXT: %16 = compute [%14, %15]  ;{{.*}}
// CHECK-NEXT: %17 = load Global(ms_Shared)  ;{{.*}}
// CHECK-NEXT: %18 = compute [%16, %17]  ;{{.*}}
// CHECK-NEXT: %19 = compute [num]  ;{{.*}}
// CHECK-NEXT: %20 = compute [%18, %19]  ;{{.*}}
// CHECK-NEXT: ret [%20]  ;{{.*}}
// CHECK-NEXT: scopeend Local(lr)  ;{{.*}}
// CHECK-NEXT: scopeend Local(l)  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N14 { int f(CValue v, CValue *p) { return v.m_Value + p->m_Value + v.m_rValue + p->m_rValue + v.ms_Shared; } }
// CHECK-LABEL: root N14::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(v) v  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(v).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %3 = deref %2  ;{{.*}}
// CHECK-NEXT: %4 = field %3 m_Value  ;{{.*}}
// CHECK-NEXT: %5 = load %4  ;{{.*}}
// CHECK-NEXT: %6 = compute [%1, %5]  ;{{.*}}
// CHECK-NEXT: %7 = load Local(v).Field(m_rValue)  ;{{.*}}
// CHECK-NEXT: %8 = deref %7  ;{{.*}}
// CHECK-NEXT: %9 = load %8  ;{{.*}}
// CHECK-NEXT: %10 = compute [%6, %9]  ;{{.*}}
// CHECK-NEXT: %11 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %12 = deref %11  ;{{.*}}
// CHECK-NEXT: %13 = field %12 m_rValue  ;{{.*}}
// CHECK-NEXT: %14 = load %13  ;{{.*}}
// CHECK-NEXT: %15 = deref %14  ;{{.*}}
// CHECK-NEXT: %16 = load %15  ;{{.*}}
// CHECK-NEXT: %17 = compute [%10, %16]  ;{{.*}}
// CHECK-NEXT: %18 = load Global(ms_Shared)  ;{{.*}}
// CHECK-NEXT: %19 = compute [%17, %18]  ;{{.*}}
// CHECK-NEXT: ret [%19]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N15 { struct C { int m; int f() { return this->m + m; } }; }
// CHECK-LABEL: root N15::C::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load This.Field(m)  ;{{.*}}
// CHECK-NEXT: %2 = load This.Field(m)  ;{{.*}}
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N16 { struct C { int m; int f() { return [this] { return m; }(); } }; }
// CHECK-LABEL: root N16::C::f function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(this) [&This]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %2 = load This.Field(m)  ;{{.*}} ctx 1
// CHECK-NEXT: %1 = move [%2]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// Forms that give their operand on.
namespace N17 { int f(int x) { return ((x)); } }
// CHECK-LABEL: root N17::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N18 { int f() { return fg_Constant(3); } }
// CHECK-LABEL: root N18::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct NLow::fg_Constant [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B3
namespace N19 { template <int t_Value> int f() { return t_Value; } int g() { return f<5>(); } }
// CHECK-LABEL: root N19::f<instantiation> function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root N19::g function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct N19::f throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B3
namespace N20 { bool f(CValue &a, CValue &b) { return a != b; } }
// CHECK-LABEL: root N20::f function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(a) a  ;{{.*}}
// CHECK-NEXT: param ParamReferent(b) b  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct NLow::CValue::operator== [ParamReferent(a), &ParamReferent(b)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: %2 = compute not [%1]  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B3
namespace N21 { int f(int x) { return _Generic(x, int: x, default: 0); } }
// CHECK-LABEL: root N21::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N22 { int f(int x) { return __builtin_choose_expr(1, x, 0.0); } }
// CHECK-LABEL: root N22::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N23 { template <typename... t_CTypes> int f(t_CTypes... _Values) { return _Values...[0]; } int g() { return f(1, 2); } }
// CHECK-LABEL: root N23::g function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct N23::f [num, num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B3
namespace N24 { int f(CAggregate &a) { return __builtin_dump_struct(&a, &fg_Print), 0; } }
// CHECK-LABEL: root N24::f function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(a) a  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: formfn NLow::fg_Print  ;{{.*}}
// CHECK-NEXT: %1 = call direct NLow::fg_Print [&StaticLiteral(StringLiteral).Elem(0), &StaticLiteral(StringLiteral).Elem(0)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B8
// CHECK:  B2
// CHECK-NEXT: formfn NLow::fg_Print  ;{{.*}}
// CHECK-NEXT: %2 = call direct NLow::fg_Print [&StaticLiteral(StringLiteral).Elem(0)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B8
// CHECK:  B3
// CHECK-NEXT: formfn NLow::fg_Print  ;{{.*}}
// CHECK-NEXT: %3 = load ParamReferent(a).Field(m_pValue)  ;{{.*}}
// CHECK-NEXT: %4 = call direct NLow::fg_Print [&StaticLiteral(StringLiteral).Elem(0), &StaticLiteral(StringLiteral).Elem(0), &StaticLiteral(StringLiteral).Elem(0), &StaticLiteral(StringLiteral).Elem(0), %3] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B8
// CHECK:  B4
// CHECK-NEXT: formfn NLow::fg_Print  ;{{.*}}
// CHECK-NEXT: %5 = load ParamReferent(a).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %6 = call direct NLow::fg_Print [&StaticLiteral(StringLiteral).Elem(0), &StaticLiteral(StringLiteral).Elem(0), &StaticLiteral(StringLiteral).Elem(0), &StaticLiteral(StringLiteral).Elem(0), %5] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B8
// CHECK:  B5
// CHECK-NEXT: formfn NLow::fg_Print  ;{{.*}}
// CHECK-NEXT: %7 = call direct NLow::fg_Print [&StaticLiteral(StringLiteral).Elem(0)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B8
// CHECK:  B6
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B7
namespace N25 { CObject f(CObject &a) { return true ?: a; } }
// CHECK-LABEL: root N25::f function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(a) a  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = compute [num]  ;{{.*}}
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: construct ReturnSlot NLow::CObject::CObject [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: ret [obj ReturnSlot]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// Operators.
namespace N26 { int f(int x, int *p) { int a = -x + ~x + !x; ++x; x--; int *q = p + 1; q -= 1; return a + x + (int)(q - p) + (x << 1) + (x == 2) + (x && a); } }
// CHECK-LABEL: root N26::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: %3 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %4 = compute [%3]  ;{{.*}}
// CHECK-NEXT: %5 = compute [%2, %4]  ;{{.*}}
// CHECK-NEXT: %6 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %7 = compute [%6]  ;{{.*}}
// CHECK-NEXT: %8 = compute not [%7]  ;{{.*}}
// CHECK-NEXT: %9 = compute [%8]  ;{{.*}}
// CHECK-NEXT: %10 = compute [%5, %9]  ;{{.*}}
// CHECK-NEXT: store init Local(a) [%10]  ;{{.*}}
// CHECK-NEXT: decl Local(a)  ;{{.*}}
// CHECK-NEXT: %11 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %12 = compute [%11]  ;{{.*}}
// CHECK-NEXT: store assign Local(x) [%12]  ;{{.*}}
// CHECK-NEXT: %13 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %14 = compute [%13]  ;{{.*}}
// CHECK-NEXT: store assign Local(x) [%14]  ;{{.*}}
// CHECK-NEXT: %15 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %16 = ptradd [%15, num]  ;{{.*}}
// CHECK-NEXT: store init Local(q) [%16]  ;{{.*}}
// CHECK-NEXT: decl Local(q)  ;{{.*}}
// CHECK-NEXT: %17 = load Local(q)  ;{{.*}}
// CHECK-NEXT: %18 = ptradd [%17, num]  ;{{.*}}
// CHECK-NEXT: store assign Local(q) [%18]  ;{{.*}}
// CHECK-NEXT: %19 = load Local(a)  ;{{.*}}
// CHECK-NEXT: %20 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %21 = compute [%19, %20]  ;{{.*}}
// CHECK-NEXT: %22 = load Local(q)  ;{{.*}}
// CHECK-NEXT: %23 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %24 = compute [%22, %23]  ;{{.*}}
// CHECK-NEXT: %25 = compute [%24]  ;{{.*}}
// CHECK-NEXT: %26 = compute [%21, %25]  ;{{.*}}
// CHECK-NEXT: %27 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %28 = compute [%27, num]  ;{{.*}}
// CHECK-NEXT: %29 = compute [%26, %28]  ;{{.*}}
// CHECK-NEXT: %30 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %31 = compute [%30, num]  ;{{.*}}
// CHECK-NEXT: %32 = compute [%31]  ;{{.*}}
// CHECK-NEXT: %33 = compute [%29, %32]  ;{{.*}}
// CHECK-NEXT: %34 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %35 = compute [%34]  ;{{.*}}
// CHECK-NEXT: branch %35 -> B2 B3
// CHECK:  B2
// CHECK-NEXT: %36 = load Local(a)  ;{{.*}}
// CHECK-NEXT: %37 = compute [%36]  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: %38 = compute [%35, %37]  ;{{.*}}
// CHECK-NEXT: %39 = compute [%38]  ;{{.*}}
// CHECK-NEXT: %40 = compute [%33, %39]  ;{{.*}}
// CHECK-NEXT: ret [%40]  ;{{.*}}
// CHECK-NEXT: scopeend Local(q)  ;{{.*}}
// CHECK-NEXT: scopeend Local(a)  ;{{.*}}
// CHECK-NEXT: goto -> B4
namespace N27 { int f(int x) { x = 3; x += 2; return x; } }
// CHECK-LABEL: root N27::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store assign Local(x) [num]  ;{{.*}}
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %2 = compute [%1, num]  ;{{.*}}
// CHECK-NEXT: store assign Local(x) [%2]  ;{{.*}}
// CHECK-NEXT: %3 = load Local(x)  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N28 { int f(CAggregate &a, int CAggregate::*pm, int (CValue::*pf)() const, CValue &v) { return a.*pm + (v.*pf)(); } }
// CHECK-LABEL: root N28::f function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(a) a  ;{{.*}}
// CHECK-NEXT: param Local(pm) pm  ;{{.*}}
// CHECK-NEXT: decl Local(pm)  ;{{.*}}
// CHECK-NEXT: param Local(pf) pf  ;{{.*}}
// CHECK-NEXT: decl Local(pf)  ;{{.*}}
// CHECK-NEXT: param ParamReferent(v) v  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(pm)  ;{{.*}}
// CHECK-NEXT: %2 = field &ParamReferent(a) [%1]  ;{{.*}}
// CHECK-NEXT: %3 = load %2  ;{{.*}}
// CHECK-NEXT: %4 = load Local(pf)  ;{{.*}}
// CHECK-NEXT: %5 = call indirect via %4 [ParamReferent(v)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: %6 = compute [%3, %5]  ;{{.*}}
// CHECK-NEXT: ret [%6]  ;{{.*}}
// CHECK-NEXT: goto -> B3
namespace N29 { int f(int c, int x, int y) { return c ? x : y; } }
// CHECK-LABEL: root N29::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(c) c  ;{{.*}}
// CHECK-NEXT: decl Local(c)  ;{{.*}}
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: param Local(y) y  ;{{.*}}
// CHECK-NEXT: decl Local(y)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(c)  ;{{.*}}
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: branch %2 -> B2 B3
// CHECK:  B2
// CHECK-NEXT: %3 = move [Local(x)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: %3 = move [Local(y)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: goto -> B5
namespace N30 { int *f(int *p, int *q) { return p ?: q; } }
// CHECK-LABEL: root N30::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: param Local(q) q  ;{{.*}}
// CHECK-NEXT: decl Local(q)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = move [Local(p)]  ;{{.*}}
// CHECK-NEXT: %2 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %3 = compute truth [%2]  ;{{.*}}
// CHECK-NEXT: branch %3 -> B3 B2
// CHECK:  B2
// CHECK-NEXT: %1 = move [Local(q)]  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: %4 = load %1  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: goto -> B4
namespace N31 { int f(int (&a)[4], int *p, int i) { return a[2] + a[i] + p[0] + p[i] + 1[p]; } }
// CHECK-LABEL: root N31::f function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(a) a  ;{{.*}}
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: param Local(i) i  ;{{.*}}
// CHECK-NEXT: decl Local(i)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load ParamReferent(a).Elem(2)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(i)  ;{{.*}}
// CHECK-NEXT: %3 = load ParamReferent(a).Elem(*)  ;{{.*}}
// CHECK-NEXT: %4 = compute [%1, %3]  ;{{.*}}
// CHECK-NEXT: %5 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %6 = deref %5  ;{{.*}}
// CHECK-NEXT: %7 = load %6  ;{{.*}}
// CHECK-NEXT: %8 = compute [%4, %7]  ;{{.*}}
// CHECK-NEXT: %9 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %10 = load Local(i)  ;{{.*}}
// CHECK-NEXT: %11 = ptradd [%9, %10]  ;{{.*}}
// CHECK-NEXT: %12 = deref %11  ;{{.*}}
// CHECK-NEXT: %13 = load %12  ;{{.*}}
// CHECK-NEXT: %14 = compute [%8, %13]  ;{{.*}}
// CHECK-NEXT: %15 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %16 = ptradd [%15, num]  ;{{.*}}
// CHECK-NEXT: %17 = deref %16  ;{{.*}}
// CHECK-NEXT: %18 = load %17  ;{{.*}}
// CHECK-NEXT: %19 = compute [%14, %18]  ;{{.*}}
// CHECK-NEXT: ret [%19]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N32 { float f(CMatrix2 m) { return m[0][1]; } }
// CHECK-LABEL: root N32::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(m) m  ;{{.*}}
// CHECK-NEXT: decl Local(m)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(m)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N33 { float f(CFloat4 v) { CFloat4 w = __builtin_shufflevector(v, v, 0, 1, 2, 3); return w.x + v[1] + __builtin_convertvector((CInt4){1, 2, 3, 4}, CFloat4)[0]; } }
// CHECK-LABEL: root N33::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(v) v  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = compute [Local(v), Local(v), num, num, num, num]  ;{{.*}}
// CHECK-NEXT: store init Local(w) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(w)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(w)  ;{{.*}}
// CHECK-NEXT: %3 = load Local(v)  ;{{.*}}
// CHECK-NEXT: %4 = compute [%2, %3]  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(CompoundLiteralExpr).Elem(0) [num]  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(CompoundLiteralExpr).Elem(1) [num]  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(CompoundLiteralExpr).Elem(2) [num]  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(CompoundLiteralExpr).Elem(3) [num]  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(CompoundLiteralExpr)  ;{{.*}}
// CHECK-NEXT: %5 = compute [obj Temporary#1(CompoundLiteralExpr)]  ;{{.*}}
// CHECK-NEXT: store init Temporary#2(MaterializeTemporaryExpr) [%5]  ;{{.*}}
// CHECK-NEXT: decl Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %6 = load Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %7 = compute [%4, %6]  ;{{.*}}
// CHECK-NEXT: ret [%7]  ;{{.*}}
// CHECK-NEXT: expire Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(CompoundLiteralExpr)  ;{{.*}}
// CHECK-NEXT: scopeend Local(w)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// Casts.
namespace N35 { long f(CMore *p, void *v, const int *c, CPolymorphic &r, long l) { CPolymorphic *b = p; CMore *d = static_cast<CMore *>(b); CMore *e = dynamic_cast<CMore *>(b); int *u = const_cast<int *>(c); int *i = reinterpret_cast<int *>(l); long n = (long)u; CMore &m = dynamic_cast<CMore &>(r); return n + (d == e) + (long)i + (long)v + (long)&m; } }
// CHECK-LABEL: root N35::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: param Local(v) v  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: param Local(c) c  ;{{.*}}
// CHECK-NEXT: decl Local(c)  ;{{.*}}
// CHECK-NEXT: param ParamReferent(r) r  ;{{.*}}
// CHECK-NEXT: param Local(l) l  ;{{.*}}
// CHECK-NEXT: decl Local(l)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = ptr base CPolymorphic [%1]  ;{{.*}}
// CHECK-NEXT: store init Local(b) [%2]  ;{{.*}}
// CHECK-NEXT: decl Local(b)  ;{{.*}}
// CHECK-NEXT: %3 = load Local(b)  ;{{.*}}
// CHECK-NEXT: %4 = ptr derived CMore [%3]  ;{{.*}}
// CHECK-NEXT: store init Local(d) [%4]  ;{{.*}}
// CHECK-NEXT: decl Local(d)  ;{{.*}}
// CHECK-NEXT: %5 = load Local(b)  ;{{.*}}
// CHECK-NEXT: %6 = ptr derived CMore [%5]  ;{{.*}}
// CHECK-NEXT: store init Local(e) [%6]  ;{{.*}}
// CHECK-NEXT: decl Local(e)  ;{{.*}}
// CHECK-NEXT: %7 = load Local(c)  ;{{.*}}
// CHECK-NEXT: %8 = ptr unconst [%7]  ;{{.*}}
// CHECK-NEXT: store init Local(u) [%8]  ;{{.*}}
// CHECK-NEXT: decl Local(u)  ;{{.*}}
// CHECK-NEXT: %9 = load Local(l)  ;{{.*}}
// CHECK-NEXT: %10 = ptr fromint [%9]  ;{{.*}}
// CHECK-NEXT: store init Local(i) [%10]  ;{{.*}}
// CHECK-NEXT: decl Local(i)  ;{{.*}}
// CHECK-NEXT: %11 = load Local(u)  ;{{.*}}
// CHECK-NEXT: %12 = ptr toint [%11]  ;{{.*}}
// CHECK-NEXT: store init Local(n) [%12]  ;{{.*}}
// CHECK-NEXT: decl Local(n)  ;{{.*}}
// CHECK-NEXT: %13 = ptr derived CMore [&ParamReferent(r)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: %14 = deref %13  ;{{.*}}
// CHECK-NEXT: %15 = addr %14  ;{{.*}}
// CHECK-NEXT: store bind Local(m) [%15]  ;{{.*}}
// CHECK-NEXT: decl Local(m)  ;{{.*}}
// CHECK-NEXT: %16 = load Local(n)  ;{{.*}}
// CHECK-NEXT: %17 = load Local(d)  ;{{.*}}
// CHECK-NEXT: %18 = load Local(e)  ;{{.*}}
// CHECK-NEXT: %19 = compute eq [%17, %18]  ;{{.*}}
// CHECK-NEXT: %20 = compute [%19]  ;{{.*}}
// CHECK-NEXT: %21 = compute [%16, %20]  ;{{.*}}
// CHECK-NEXT: %22 = load Local(i)  ;{{.*}}
// CHECK-NEXT: %23 = ptr toint [%22]  ;{{.*}}
// CHECK-NEXT: %24 = compute [%21, %23]  ;{{.*}}
// CHECK-NEXT: %25 = load Local(v)  ;{{.*}}
// CHECK-NEXT: %26 = ptr toint [%25]  ;{{.*}}
// CHECK-NEXT: %27 = compute [%24, %26]  ;{{.*}}
// CHECK-NEXT: %28 = load Local(m)  ;{{.*}}
// CHECK-NEXT: %29 = deref %28  ;{{.*}}
// CHECK-NEXT: %30 = addr %29  ;{{.*}}
// CHECK-NEXT: %31 = ptr toint [%30]  ;{{.*}}
// CHECK-NEXT: %32 = compute [%27, %31]  ;{{.*}}
// CHECK-NEXT: ret [%32]  ;{{.*}}
// CHECK-NEXT: scopeend Local(m)  ;{{.*}}
// CHECK-NEXT: scopeend Local(n)  ;{{.*}}
// CHECK-NEXT: scopeend Local(i)  ;{{.*}}
// CHECK-NEXT: scopeend Local(u)  ;{{.*}}
// CHECK-NEXT: scopeend Local(e)  ;{{.*}}
// CHECK-NEXT: scopeend Local(d)  ;{{.*}}
// CHECK-NEXT: scopeend Local(b)  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B3
// CHECK-NEXT: scopeend Local(n)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: scopeend Local(i)  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: scopeend Local(u)  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: scopeend Local(e)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: scopeend Local(d)  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: scopeend Local(b)  ;{{.*}}
// CHECK-NEXT: goto -> B10
namespace N36 { int f(float x) { return int(x) + (int)x + __builtin_bit_cast(int, x); } }
// CHECK-LABEL: root N36::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: %3 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %4 = compute [%3]  ;{{.*}}
// CHECK-NEXT: %5 = compute [%2, %4]  ;{{.*}}
// CHECK-NEXT: %6 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %7 = compute [%6]  ;{{.*}}
// CHECK-NEXT: %8 = compute [%5, %7]  ;{{.*}}
// CHECK-NEXT: ret [%8]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N37 { int f(int (*pf)(int *), int *p) { return pf(p) + fg_Read(p); } }
// CHECK-LABEL: root N37::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(pf) pf  ;{{.*}}
// CHECK-NEXT: decl Local(pf)  ;{{.*}}
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(pf)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %3 = call indirect via %1 [%2] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B5
// CHECK:  B2
// CHECK-NEXT: %4 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %5 = call direct NLow::fg_Read [%4] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B5
// CHECK:  B3
// CHECK-NEXT: %6 = compute [%3, %5]  ;{{.*}}
// CHECK-NEXT: ret [%6]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// Calls.
namespace N38 { int f(CValue &v, int *p, int x) { return v.f_Get() + v[1] + v(2) + v.f_Explicit(3) + fg_Take(p, x, x) + fg_Variadic(1, p) + 5_lit; } }
// CHECK-LABEL: root N38::f function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(v) v  ;{{.*}}
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call direct NLow::CValue::f_Get [ParamReferent(v)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B10
// CHECK:  B2
// CHECK-NEXT: %2 = call direct NLow::CValue::operator[] [ParamReferent(v), num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B10
// CHECK:  B3
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: %4 = call direct NLow::CValue::operator() [ParamReferent(v), num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B10
// CHECK:  B4
// CHECK-NEXT: %5 = compute [%3, %4]  ;{{.*}}
// CHECK-NEXT: %6 = call direct NLow::CValue::f_Explicit [ParamReferent(v), num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B5 !B10
// CHECK:  B5
// CHECK-NEXT: %7 = compute [%5, %6]  ;{{.*}}
// CHECK-NEXT: %8 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %9 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %10 = call direct NLow::fg_Take [%8, &Local(x), %9] throws  ;{{.*}}
// CHECK-NEXT: goto -> B6 !B10
// CHECK:  B6
// CHECK-NEXT: %11 = compute [%7, %10]  ;{{.*}}
// CHECK-NEXT: %12 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %13 = call direct NLow::fg_Variadic [num, %12] throws  ;{{.*}}
// CHECK-NEXT: goto -> B7 !B10
// CHECK:  B7
// CHECK-NEXT: %14 = compute [%11, %13]  ;{{.*}}
// CHECK-NEXT: %15 = call direct NLow::operator""_lit [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B8 !B10
// CHECK:  B8
// CHECK-NEXT: %16 = compute [%14, %15]  ;{{.*}}
// CHECK-NEXT: ret [%16]  ;{{.*}}
// CHECK-NEXT: goto -> B9
namespace N39 { void f(int *p) { using CInt = int; p->~CInt(); } }
// CHECK-LABEL: root N39::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: endlife %2  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N40 { int f(int n, ...) { __builtin_va_list l; __builtin_va_start(l, n); int v = __builtin_va_arg(l, int); __builtin_va_end(l); return v; } }
// CHECK-LABEL: root N40::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(n) n  ;{{.*}}
// CHECK-NEXT: decl Local(n)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(l) std::__va_list::__va_list  ;{{.*}}
// CHECK-NEXT: decl Local(l)  ;{{.*}}
// CHECK-NEXT: call direct __builtin_va_start [&Local(l), &Local(n)]  ;{{.*}}
// CHECK-NEXT: %1 = call language [&Local(l)]  ;{{.*}}
// CHECK-NEXT: store init Local(v) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: call direct __builtin_va_end [&Local(l)]  ;{{.*}}
// CHECK-NEXT: %2 = load Local(v)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: scopeend Local(v)  ;{{.*}}
// CHECK-NEXT: scopeend Local(l)  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N41 { int f(int *p) { return __atomic_load_n(p, 5); } }
// CHECK-LABEL: root N41::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(p) p  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = call language [%1, num]  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// Construction.
namespace N42 { int f() { CObject a; CObject b(1); CObject c = CObject(2); return a.m_Value + b.m_Value + c.m_Value; } }
// CHECK-LABEL: root N42::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(a) NLow::CObject::CObject throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B8
// CHECK:  B2
// CHECK-NEXT: decl Local(a)  ;{{.*}}
// CHECK-NEXT: construct Local(b) NLow::CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: decl Local(b)  ;{{.*}}
// CHECK-NEXT: construct Local(c) NLow::CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5
// CHECK:  B4
// CHECK-NEXT: decl Local(c)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(a).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(b).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: %4 = load Local(c).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %5 = compute [%3, %4]  ;{{.*}}
// CHECK-NEXT: ret [%5]  ;{{.*}}
// CHECK-NEXT: dtor Local(c) NLow::CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(c)  ;{{.*}}
// CHECK-NEXT: dtor Local(b) NLow::CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(b)  ;{{.*}}
// CHECK-NEXT: dtor Local(a) NLow::CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(a)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B5
// CHECK-NEXT: dtor Local(b) NLow::CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(b)  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: dtor Local(a) NLow::CObject::~CObject  ;{{.*}}
// CHECK-NEXT: scopeend Local(a)  ;{{.*}}
// CHECK-NEXT: goto -> B8
namespace N43 { CDerived f() { return CDerived(&g_Value); } }
// CHECK-LABEL: root N43::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct ReturnSlot NLow::CDerived::CBase [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: ret [obj ReturnSlot]  ;{{.*}}
// CHECK-NEXT: goto -> B3
namespace N44 { int f(int x) { CAggregate a{&x, 2}; CAggregate b(&x, 3); int c[3]{1}; CUnion u{1}; CDefault d{}; return a.m_Value + b.m_Value + c[2] + u.m_Int + d.m_Value; } }
// CHECK-LABEL: root N44::f function
// CHECK-NEXT: context 1 default-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(a).Field(m_pValue) [&Local(x)]  ;{{.*}}
// CHECK-NEXT: store init Local(a).Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(a)  ;{{.*}}
// CHECK-NEXT: store init Local(b).Field(m_pValue) [&Local(x)]  ;{{.*}}
// CHECK-NEXT: store init Local(b).Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(b)  ;{{.*}}
// CHECK-NEXT: store init Local(c).Elem(0) [num]  ;{{.*}}
// CHECK-NEXT: store init Local(c).Elem(*) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(c)  ;{{.*}}
// CHECK-NEXT: store init Local(u).Field(m_Int) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(u)  ;{{.*}}
// CHECK-NEXT: default m_Value [&Local(d)]  ;{{.*}} ctx 1
// CHECK-NEXT: decl Local(d)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(a).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(b).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: %4 = load Local(c).Elem(2)  ;{{.*}}
// CHECK-NEXT: %5 = compute [%3, %4]  ;{{.*}}
// CHECK-NEXT: %6 = load Local(u).Field(m_Int)  ;{{.*}}
// CHECK-NEXT: %7 = compute [%5, %6]  ;{{.*}}
// CHECK-NEXT: %8 = load Local(d).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %9 = compute [%7, %8]  ;{{.*}}
// CHECK-NEXT: ret [%9]  ;{{.*}}
// CHECK-NEXT: scopeend Local(d)  ;{{.*}}
// CHECK-NEXT: scopeend Local(u)  ;{{.*}}
// CHECK-NEXT: scopeend Local(c)  ;{{.*}}
// CHECK-NEXT: scopeend Local(b)  ;{{.*}}
// CHECK-NEXT: scopeend Local(a)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root NLow::CDefault::m_Value default-initializer
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init This.Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N45 { int f() { int a[2]{}; return [a] { return a[0]; }(); } }
// CHECK-LABEL: root N45::f function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(a).Elem(*) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(a)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(a).Elem(*)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(a).Elem(*) [%1]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %3 = load Temporary#1(MaterializeTemporaryExpr).Field(a).Elem(0)  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = move [%3]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: scopeend Local(a)  ;{{.*}}
// CHECK-NEXT: goto -> B4
namespace N46 { int f() { return ((CAggregate){&g_Value, 1}).m_Value; } }
// CHECK-LABEL: root N46::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(m_pValue) [&Global(g_Value)]  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(m_Value) [num]  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %1 = load Temporary#1(MaterializeTemporaryExpr).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N47 { int fg_List(std::initializer_list<int *>); int f(int x) { return fg_List({&x}); } }
// CHECK-LABEL: root N47::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Elem(0) [&Local(x)]  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: store init Temporary#2(CXXStdInitializerListExpr) [&Temporary#1(MaterializeTemporaryExpr).Elem(0)]  ;{{.*}}
// CHECK-NEXT: decl Temporary#2(CXXStdInitializerListExpr)  ;{{.*}}
// CHECK-NEXT: %1 = call direct N47::fg_List [obj Temporary#2(CXXStdInitializerListExpr)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: expire Temporary#2(CXXStdInitializerListExpr)  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B3
// CHECK-NEXT: expire Temporary#2(CXXStdInitializerListExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B6
namespace N48 { int f() { const int &r = 3; return r + CObject(4).m_Value; } }
// CHECK-LABEL: root N48::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr) [num]  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: store bind Local(r) [&Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}}
// CHECK-NEXT: decl Local(r)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(r)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = load %2  ;{{.*}}
// CHECK-NEXT: construct Temporary#2(MaterializeTemporaryExpr) NLow::CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: decl Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: %4 = load Temporary#2(MaterializeTemporaryExpr).Field(m_Value)  ;{{.*}}
// CHECK-NEXT: %5 = compute [%3, %4]  ;{{.*}}
// CHECK-NEXT: ret [%5]  ;{{.*}}
// CHECK-NEXT: dtor Temporary#2(MaterializeTemporaryExpr) NLow::CObject::~CObject  ;{{.*}}
// CHECK-NEXT: expire Temporary#2(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: scopeend Local(r)  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B3
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: scopeend Local(r)  ;{{.*}}
// CHECK-NEXT: goto -> B6
namespace N49 { int f(int x) { return [&x, y = x] { return x + y; }(); } }
// CHECK-LABEL: root N49::f function
// CHECK-NEXT: context 1 inlined-lambda in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(MaterializeTemporaryExpr).Field(y) [%1]  ;{{.*}}
// CHECK-NEXT: store bind Temporary#1(MaterializeTemporaryExpr).Field(x) [&Local(x)]  ;{{.*}}
// CHECK-NEXT: mkclosure Temporary#1(MaterializeTemporaryExpr) <anonymous>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %3 = load Local(x)  ;{{.*}} ctx 1
// CHECK-NEXT: %4 = load Temporary#1(MaterializeTemporaryExpr).Field(y)  ;{{.*}} ctx 1
// CHECK-NEXT: %5 = compute [%3, %4]  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = move [%5]  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}}
// CHECK-NEXT: goto -> B4
namespace N50 { auto f(int x) { return [x] { return x; }; } }
// CHECK-LABEL: root N50::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init ReturnSlot.Field(x) [%1]  ;{{.*}}
// CHECK-NEXT: mkclosure leaves ReturnSlot <anonymous>  ;{{.*}}
// CHECK-NEXT: ret [obj ReturnSlot]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root N50::f(int)::(lambda)::operator() lambda
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load This.Field(x)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N51 { int f(int x) { return ({ int y = x; y; }); } }
// CHECK-LABEL: root N51::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(y) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(y)  ;{{.*}}
// CHECK-NEXT: %2 = load Local(y)  ;{{.*}}
// CHECK-NEXT: scopeend Local(y)  ;{{.*}}
// CHECK-NEXT: ret [%2]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N52 { int f() { CObject *p = new CObject(1); int *q = new int[2]; delete p; delete[] q; return 0; } }
// CHECK-LABEL: root N52::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language operator new [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B8
// CHECK:  B2
// CHECK-NEXT: construct Heap#1(CXXNewExpr) NLow::CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: store init Local(p) [&Heap#1(CXXNewExpr)]  ;{{.*}}
// CHECK-NEXT: decl Local(p)  ;{{.*}}
// CHECK-NEXT: %2 = compute [num]  ;{{.*}}
// CHECK-NEXT: %3 = call language operator new[] [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5
// CHECK:  B4
// CHECK-NEXT: store init Local(q) [&Heap#2(CXXNewExpr).Elem(0)]  ;{{.*}}
// CHECK-NEXT: decl Local(q)  ;{{.*}}
// CHECK-NEXT: %4 = load Local(p)  ;{{.*}}
// CHECK-NEXT: %5 = deref %4  ;{{.*}}
// CHECK-NEXT: dtor %5 NLow::CObject::~CObject  ;{{.*}}
// CHECK-NEXT: %6 = deref %4  ;{{.*}}
// CHECK-NEXT: endlife %6  ;{{.*}}
// CHECK-NEXT: call language operator delete [%4]  ;{{.*}}
// CHECK-NEXT: %7 = load Local(q)  ;{{.*}}
// CHECK-NEXT: %8 = ptradd [%7, num]  ;{{.*}}
// CHECK-NEXT: %9 = deref %8  ;{{.*}}
// CHECK-NEXT: endlife %9  ;{{.*}}
// CHECK-NEXT: call language operator delete[] [%7]  ;{{.*}}
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: scopeend Local(q)  ;{{.*}}
// CHECK-NEXT: scopeend Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B5
// CHECK-NEXT: scopeend Local(p)  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B6
// CHECK-NEXT: call language operator delete [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B8
void *operator new(unsigned long, void *_pAt) noexcept;
namespace N53 { void f(void *v) { new (v) CObject(1); } }
// CHECK-LABEL: root N53::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(v) v  ;{{.*}}
// CHECK-NEXT: decl Local(v)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(v)  ;{{.*}}
// CHECK-NEXT: %2 = call language operator new [num, %1]  ;{{.*}}
// CHECK-NEXT: %3 = deref %1  ;{{.*}}
// CHECK-NEXT: construct %3 NLow::CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
namespace N54 { void f(int x) { if (x) throw CObject(1); throw; } }
// CHECK-LABEL: root N54::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: branch %2 -> B2 B4
// CHECK:  B2
// CHECK-NEXT: construct Exception#1(CXXThrowExpr) NLow::CObject::CObject [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: decl Exception#1(CXXThrowExpr)  ;{{.*}}
// CHECK-NEXT: throw Exception#1(CXXThrowExpr) throws  ;{{.*}}
// CHECK-NEXT: goto -> !B6
// CHECK:  B4
// CHECK-NEXT: throw throws  ;{{.*}}
// CHECK-NEXT: goto -> !B6
// Statements.
namespace N55 { int f(int x) { static int *s = &g_Value; int a = x, *b = &a; return *s + *b; } }
// CHECK-LABEL: root N55::f function
// CHECK-NEXT: context 1 static-initializer in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: once Global(s) -> B2 B3
// CHECK:  B2
// CHECK-NEXT: store init Global(s) [&Global(g_Value)]  ;{{.*}}
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: store init Local(a) [%1]  ;{{.*}}
// CHECK-NEXT: decl Local(a)  ;{{.*}}
// CHECK-NEXT: store init Local(b) [&Local(a)]  ;{{.*}}
// CHECK-NEXT: decl Local(b)  ;{{.*}}
// CHECK-NEXT: %2 = load Global(s)  ;{{.*}}
// CHECK-NEXT: %3 = deref %2  ;{{.*}}
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: %5 = load Local(b)  ;{{.*}}
// CHECK-NEXT: %6 = deref %5  ;{{.*}}
// CHECK-NEXT: %7 = load %6  ;{{.*}}
// CHECK-NEXT: %8 = compute [%4, %7]  ;{{.*}}
// CHECK-NEXT: ret [%8]  ;{{.*}}
// CHECK-NEXT: scopeend Local(b)  ;{{.*}}
// CHECK-NEXT: scopeend Local(a)  ;{{.*}}
// CHECK-NEXT: goto -> B4
namespace N56 { int f(CAggregate &a) { auto &[p, v] = a; return v; } }
// CHECK-LABEL: root N56::f function
// CHECK-NEXT: context 1 binding in 0
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(a) a  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store bind Local([p,v]) [&ParamReferent(a)]  ;{{.*}}
// CHECK-NEXT: decl Local([p,v])  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %1 = load Local([p,v])  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = deref %1  ;{{.*}} ctx 1
// CHECK-NEXT: %3 = field %2 m_Value  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: %4 = load %3  ;{{.*}}
// CHECK-NEXT: ret [%4]  ;{{.*}}
// CHECK-NEXT: scopeend Local([p,v])  ;{{.*}}
// CHECK-NEXT: goto -> B4
namespace N57 { void fg_Throw(); int f() { try { fg_Throw(); } catch (int e) { return e; } return 0; } }
// CHECK-LABEL: root N57::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: call direct N57::fg_Throw throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B3
// CHECK-NEXT: dispatch -> B4 !B6
// CHECK:  B4
// CHECK-NEXT: catchparam Local(e)  ;{{.*}}
// CHECK-NEXT: decl Local(e)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(e)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: scopeend Local(e)  ;{{.*}}
// CHECK-NEXT: goto -> B5
namespace N58 { int f(int x) { while (x) { if (x == 3) break; --x; } for (int i = 0; i < x; ++i) continue; do x++; while (x < 9); switch (x) { case 1: return 1; default: break; } goto End; End: return x; } }
// CHECK-LABEL: root N58::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %2 = compute [%1]  ;{{.*}}
// CHECK-NEXT: branch %2 -> B2 B4
// CHECK:  B2
// CHECK-NEXT: %3 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %4 = compute [%3, num]  ;{{.*}}
// CHECK-NEXT: branch %4 -> B4 B3
// CHECK:  B3
// CHECK-NEXT: %5 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %6 = compute [%5]  ;{{.*}}
// CHECK-NEXT: store assign Local(x) [%6]  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B4
// CHECK-NEXT: store init Local(i) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(i)  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: %7 = load Local(i)  ;{{.*}}
// CHECK-NEXT: %8 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %9 = compute [%7, %8]  ;{{.*}}
// CHECK-NEXT: branch %9 -> B6 B7
// CHECK:  B6
// CHECK-NEXT: %16 = load Local(i)  ;{{.*}}
// CHECK-NEXT: %17 = compute [%16]  ;{{.*}}
// CHECK-NEXT: store assign Local(i) [%17]  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B7
// CHECK-NEXT: scopeend Local(i)  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK:  B8
// CHECK-NEXT: %10 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %11 = compute [%10]  ;{{.*}}
// CHECK-NEXT: store assign Local(x) [%11]  ;{{.*}}
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: %12 = load Local(x)  ;{{.*}}
// CHECK-NEXT: %13 = compute [%12, num]  ;{{.*}}
// CHECK-NEXT: branch %13 -> B8 B10
// CHECK:  B10
// CHECK-NEXT: %14 = load Local(x)  ;{{.*}}
// CHECK-NEXT: switch %14 -> B11 B12
// CHECK:  B11
// CHECK-NEXT: ret [num]  ;{{.*}}
// CHECK-NEXT: goto -> B13
// CHECK:  B12
// CHECK-NEXT: %15 = load Local(x)  ;{{.*}}
// CHECK-NEXT: ret [%15]  ;{{.*}}
// CHECK-NEXT: goto -> B13
namespace N59 { int f(int (&a)[2]) { int s = 0; for (int e : a) s += e; return s; } }
// CHECK-LABEL: root N59::f function
// CHECK:  B0 entry
// CHECK-NEXT: param ParamReferent(a) a  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(s) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(s)  ;{{.*}}
// CHECK-NEXT: store bind Local(__range1) [&ParamReferent(a)]  ;{{.*}}
// CHECK-NEXT: decl Local(__range1)  ;{{.*}}
// CHECK-NEXT: %1 = load Local(__range1)  ;{{.*}}
// CHECK-NEXT: %2 = deref %1  ;{{.*}}
// CHECK-NEXT: %3 = elem %2 0  ;{{.*}}
// CHECK-NEXT: %4 = addr %3  ;{{.*}}
// CHECK-NEXT: store init Local(__begin1) [%4]  ;{{.*}}
// CHECK-NEXT: decl Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %5 = load Local(__range1)  ;{{.*}}
// CHECK-NEXT: %6 = deref %5  ;{{.*}}
// CHECK-NEXT: %7 = elem %6 0  ;{{.*}}
// CHECK-NEXT: %8 = addr %7  ;{{.*}}
// CHECK-NEXT: %9 = ptradd [%8, num]  ;{{.*}}
// CHECK-NEXT: store init Local(__end1) [%9]  ;{{.*}}
// CHECK-NEXT: decl Local(__end1)  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B2
// CHECK-NEXT: %10 = load Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %11 = load Local(__end1)  ;{{.*}}
// CHECK-NEXT: %12 = compute ne [%10, %11]  ;{{.*}}
// CHECK-NEXT: branch %12 -> B3 B5
// CHECK:  B3
// CHECK-NEXT: %14 = load Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %15 = deref %14  ;{{.*}}
// CHECK-NEXT: %16 = load %15  ;{{.*}}
// CHECK-NEXT: store init Local(e) [%16]  ;{{.*}}
// CHECK-NEXT: decl Local(e)  ;{{.*}}
// CHECK-NEXT: %17 = load Local(e)  ;{{.*}}
// CHECK-NEXT: %18 = load Local(s)  ;{{.*}}
// CHECK-NEXT: %19 = compute [%18, %17]  ;{{.*}}
// CHECK-NEXT: store assign Local(s) [%19]  ;{{.*}}
// CHECK-NEXT: scopeend Local(e)  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: %20 = load Local(__begin1)  ;{{.*}}
// CHECK-NEXT: %21 = ptradd [%20, num]  ;{{.*}}
// CHECK-NEXT: store assign Local(__begin1) [%21]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK:  B5
// CHECK-NEXT: scopeend Local(__end1)  ;{{.*}}
// CHECK-NEXT: scopeend Local(__begin1)  ;{{.*}}
// CHECK-NEXT: scopeend Local(__range1)  ;{{.*}}
// CHECK-NEXT: %13 = load Local(s)  ;{{.*}}
// CHECK-NEXT: ret [%13]  ;{{.*}}
// CHECK-NEXT: scopeend Local(s)  ;{{.*}}
// CHECK-NEXT: goto -> B6
namespace N60 { int f(int x) { if consteval { return 1; } else { return x; } } }
// CHECK-LABEL: root N60::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
namespace N61 { int f(int x) { [[assume(x > 0)]]; [[likely]] return x; } }
// CHECK-LABEL: root N61::f function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(x)  ;{{.*}}
// CHECK-NEXT: ret [%1]  ;{{.*}}
// CHECK-NEXT: goto -> B2
// An expansion statement: the CFG has nothing of it, so nothing is lowered
// (counted as unknown, LOWERING.md §11).
namespace N62 { void f() { template for (int e : {1, 2}) (void)e; } }
// CHECK-LABEL: root N62::f function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// Coroutines.
namespace N63 { TCFuture<int> f(int x) { co_return x; } }
// CHECK-LABEL: root N63::f function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 coroutine-part in 0
// CHECK-NEXT: context 6 root in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK-NEXT: context 10 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: param Local(x) x  ;{{.*}}
// CHECK-NEXT: decl Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B29
// CHECK:  B2
// CHECK-NEXT: %3 = load Local(x)  ;{{.*}} ctx 2
// CHECK-NEXT: store init Local(x') [%3]  ;{{.*}} ctx 2
// CHECK-NEXT: decl frame Local(x')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: construct Local(__promise) NMib::NConcurrency::TCFuture<int>::CPromise::CPromise  ;{{.*}} ctx 3
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4
// CHECK:  B4
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B5 !B25
// CHECK:  B5
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: scopeend Local(x)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B7
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B8 !B25
// CHECK:  B8
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %4 = call language NMib::NConcurrency::CInitialSuspend::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %4 -> B10 B9
// CHECK:  B9
// CHECK-NEXT: %5 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%5] -> Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language NMib::NConcurrency::CInitialSuspend::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 ~B20
// CHECK:  B10
// CHECK-NEXT: call language NMib::NConcurrency::CInitialSuspend::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11
// CHECK:  B11
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::return_value [Local(__promise), &Local(x')] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B12 !B13
// CHECK:  B12
// CHECK-NEXT: coret  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B14
// CHECK:  B13
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B14 !B29
// CHECK:  B14
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::final_suspend [Local(__promise)] -> Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: %6 = call language std::suspend_never::await_ready [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: branch %6 -> B16 B15
// CHECK:  B15
// CHECK-NEXT: %7 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%7] -> Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#4(MaterializeTemporaryExpr), obj Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: suspend final  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B16 ~B17
// CHECK:  B16
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: expire maybe Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: expire maybe Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B23
// CHECK:  B17
// CHECK-NEXT: expire Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B18
// CHECK:  B18
// CHECK-NEXT: expire Temporary#5(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B19
// CHECK:  B19
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B23
// CHECK:  B20
// CHECK-NEXT: expire Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B21
// CHECK:  B21
// CHECK-NEXT: expire Temporary#2(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B22
// CHECK:  B22
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: scopeend Local(x')  ;{{.*}}
// CHECK-NEXT: goto -> B24
// CHECK:  B24
// CHECK-NEXT: %8 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %9 = call language __builtin_coro_free [%8]  ;{{.*}} ctx 9
// CHECK-NEXT: %10 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%9, %10]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B28
// CHECK:  B25
// CHECK-NEXT: scopeend Local(x')  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B26
// CHECK:  B26
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B27
// CHECK:  B27
// CHECK-NEXT: %11 = call language __builtin_coro_frame  ;{{.*}} ctx 10
// CHECK-NEXT: %12 = call language __builtin_coro_free [%11]  ;{{.*}} ctx 10
// CHECK-NEXT: %13 = call language __builtin_coro_size  ;{{.*}} ctx 10
// CHECK-NEXT: call language operator delete [%12, %13]  ;{{.*}} ctx 10
// CHECK-NEXT: goto -> B29
namespace N64 { TCFuture<int> f() { co_return co_await fg_Work(); } }
// CHECK-LABEL: root N64::f function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 coroutine-part in 0
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B41
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) NMib::NConcurrency::TCFuture<int>::CPromise::CPromise  ;{{.*}} ctx 2
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4 !B38
// CHECK:  B4
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6 !B38
// CHECK:  B6
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call language NMib::NConcurrency::CInitialSuspend::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B8 B7
// CHECK:  B7
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call language NMib::NConcurrency::CInitialSuspend::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8 ~B33
// CHECK:  B8
// CHECK-NEXT: call language NMib::NConcurrency::CInitialSuspend::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: expire maybe Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: expire maybe Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: call direct NLow::fg_Work -> Temporary#4(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 !B26
// CHECK:  B10
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %5 = call language NMib::NConcurrency::TCFuture<int>::CPromise::await_transform [Local(__promise), &Temporary#4(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B11 !B25
// CHECK:  B11
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::operator co_await [%5] -> Temporary#5(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B12 !B25
// CHECK:  B12
// CHECK-NEXT: decl Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %6 = call language NMib::NConcurrency::TCAwaiter<int>::await_ready [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %6 -> B14 B13
// CHECK:  B13
// CHECK-NEXT: %7 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%7] -> Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#7(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#6(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language NMib::NConcurrency::TCAwaiter<int>::await_suspend [Temporary#5(MaterializeTemporaryExpr), obj Temporary#7(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend await  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B14 ~B21
// CHECK:  B14
// CHECK-NEXT: %8 = call language NMib::NConcurrency::TCAwaiter<int>::await_resume [Temporary#5(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: store init Temporary#8(MaterializeTemporaryExpr) [%8]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::return_value [Local(__promise), &Temporary#8(MaterializeTemporaryExpr)] throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B15 !B16
// CHECK:  B15
// CHECK-NEXT: coret  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B27
// CHECK:  B16
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B17
// CHECK:  B17
// CHECK-NEXT: expire Temporary#8(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B18
// CHECK:  B18
// CHECK-NEXT: expire maybe Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B19
// CHECK:  B19
// CHECK-NEXT: expire maybe Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B20
// CHECK:  B20
// CHECK-NEXT: expire Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26
// CHECK:  B21
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B22
// CHECK:  B22
// CHECK-NEXT: expire Temporary#7(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: expire Temporary#6(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B24
// CHECK:  B24
// CHECK-NEXT: expire Temporary#5(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B36
// CHECK:  B25
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B26
// CHECK:  B26
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B27 !B41
// CHECK:  B27
// CHECK-NEXT: call language NMib::NConcurrency::TCFuture<int>::CPromise::final_suspend [Local(__promise)] -> Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: %9 = call language std::suspend_never::await_ready [Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: branch %9 -> B29 B28
// CHECK:  B28
// CHECK-NEXT: %10 = call language __builtin_coro_frame  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::coroutine_handle<NMib::NConcurrency::TCFuture<int>::CPromise>::from_address [%10] -> Temporary#10(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#10(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: construct Temporary#11(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#10(CallExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: decl Temporary#11(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#9(MaterializeTemporaryExpr), obj Temporary#11(ImplicitCastExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: suspend final  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B29 ~B30
// CHECK:  B29
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#9(MaterializeTemporaryExpr)]  ;{{.*}} ctx 7
// CHECK-NEXT: expire maybe Temporary#11(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: expire maybe Temporary#10(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: expire Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B36
// CHECK:  B30
// CHECK-NEXT: expire Temporary#11(ImplicitCastExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B31
// CHECK:  B31
// CHECK-NEXT: expire Temporary#10(CallExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B32
// CHECK:  B32
// CHECK-NEXT: expire Temporary#9(MaterializeTemporaryExpr)  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B36
// CHECK:  B33
// CHECK-NEXT: expire Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B34
// CHECK:  B34
// CHECK-NEXT: expire Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B35
// CHECK:  B35
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B36
// CHECK:  B36
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: goto -> B37
// CHECK:  B37
// CHECK-NEXT: %11 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: %12 = call language __builtin_coro_free [%11]  ;{{.*}} ctx 8
// CHECK-NEXT: %13 = call language __builtin_coro_size  ;{{.*}} ctx 8
// CHECK-NEXT: call language operator delete [%12, %13]  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B40
// CHECK:  B38
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B39
// CHECK:  B39
// CHECK-NEXT: %14 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %15 = call language __builtin_coro_free [%14]  ;{{.*}} ctx 9
// CHECK-NEXT: %16 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%15, %16]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B41
namespace N65 { CGenerator f() { co_yield 1; } }
// CHECK-LABEL: root N65::f function
// CHECK-NEXT: context 1 coroutine-part in 0
// CHECK-NEXT: context 2 coroutine-part in 0
// CHECK-NEXT: context 3 coroutine-part in 0
// CHECK-NEXT: context 4 coroutine-part in 0
// CHECK-NEXT: context 5 root in 0
// CHECK-NEXT: context 6 coroutine-part in 5
// CHECK-NEXT: context 7 coroutine-part in 0
// CHECK-NEXT: context 8 coroutine-part in 0
// CHECK-NEXT: context 9 coroutine-part in 0
// CHECK-NEXT: context 10 coroutine-part in 0
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = call language __builtin_coro_size  ;{{.*}} ctx 1
// CHECK-NEXT: %2 = call language operator new [%1] throws  ;{{.*}} ctx 1
// CHECK-NEXT: goto -> B2 !B33
// CHECK:  B2
// CHECK-NEXT: construct Local(__promise) NLow::CGenerator::promise_type::promise_type  ;{{.*}} ctx 2
// CHECK-NEXT: decl frame Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B3
// CHECK:  B3
// CHECK-NEXT: call language NLow::CGenerator::promise_type::get_return_object [Local(__promise)] -> ReturnSlot throws  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B4 !B30
// CHECK:  B4
// CHECK-NEXT: rampret [obj ReturnSlot]  ;{{.*}} ctx 3
// CHECK-NEXT: goto -> B5
// CHECK:  B5
// CHECK-NEXT: call language NLow::CGenerator::promise_type::initial_suspend [Local(__promise)] -> Temporary#1(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B6 !B30
// CHECK:  B6
// CHECK-NEXT: decl Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: %3 = call language std::suspend_never::await_ready [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: branch %3 -> B8 B7
// CHECK:  B7
// CHECK-NEXT: %4 = call language __builtin_coro_frame  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::coroutine_handle<NLow::CGenerator::promise_type>::from_address [%4] -> Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: construct Temporary#3(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#2(CallExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: decl Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#1(MaterializeTemporaryExpr), obj Temporary#3(ImplicitCastExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: suspend initial  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B8 ~B25
// CHECK:  B8
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#1(MaterializeTemporaryExpr)]  ;{{.*}} ctx 4
// CHECK-NEXT: expire maybe Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: expire maybe Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B9
// CHECK:  B9
// CHECK-NEXT: call language NLow::CGenerator::promise_type::yield_value [Local(__promise), num] -> Temporary#4(MaterializeTemporaryExpr) throws  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B10 !B18
// CHECK:  B10
// CHECK-NEXT: decl Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: %5 = call language std::suspend_never::await_ready [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: branch %5 -> B12 B11
// CHECK:  B11
// CHECK-NEXT: %6 = call language __builtin_coro_frame  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::coroutine_handle<NLow::CGenerator::promise_type>::from_address [%6] -> Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: construct Temporary#6(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#5(CallExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: decl Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#4(MaterializeTemporaryExpr), obj Temporary#6(ImplicitCastExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: suspend yield  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B12 ~B15
// CHECK:  B12
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#4(MaterializeTemporaryExpr)]  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire maybe Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B13
// CHECK:  B13
// CHECK-NEXT: call language NLow::CGenerator::promise_type::return_void [Local(__promise)] throws  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B14 !B18
// CHECK:  B14
// CHECK-NEXT: coret  ;{{.*}} ctx 6
// CHECK-NEXT: goto -> B19
// CHECK:  B15
// CHECK-NEXT: expire Temporary#6(ImplicitCastExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B16
// CHECK:  B16
// CHECK-NEXT: expire Temporary#5(CallExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B17
// CHECK:  B17
// CHECK-NEXT: expire Temporary#4(MaterializeTemporaryExpr)  ;{{.*}} ctx 5
// CHECK-NEXT: goto -> B28
// CHECK:  B18
// CHECK-NEXT: call language NLow::CGenerator::promise_type::unhandled_exception [Local(__promise)] throws  ;{{.*}} ctx 7
// CHECK-NEXT: goto -> B19 !B33
// CHECK:  B19
// CHECK-NEXT: call language NLow::CGenerator::promise_type::final_suspend [Local(__promise)] -> Temporary#7(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#7(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: %7 = call language std::suspend_never::await_ready [Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: branch %7 -> B21 B20
// CHECK:  B20
// CHECK-NEXT: %8 = call language __builtin_coro_frame  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::coroutine_handle<NLow::CGenerator::promise_type>::from_address [%8] -> Temporary#8(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#8(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: construct Temporary#9(ImplicitCastExpr) std::coroutine_handle<>::coroutine_handle [obj Temporary#8(CallExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: decl Temporary#9(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: call language std::suspend_never::await_suspend [Temporary#7(MaterializeTemporaryExpr), obj Temporary#9(ImplicitCastExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: suspend final  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B21 ~B22
// CHECK:  B21
// CHECK-NEXT: call language std::suspend_never::await_resume [Temporary#7(MaterializeTemporaryExpr)]  ;{{.*}} ctx 8
// CHECK-NEXT: expire maybe Temporary#9(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: expire maybe Temporary#8(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: expire Temporary#7(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B28
// CHECK:  B22
// CHECK-NEXT: expire Temporary#9(ImplicitCastExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B23
// CHECK:  B23
// CHECK-NEXT: expire Temporary#8(CallExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B24
// CHECK:  B24
// CHECK-NEXT: expire Temporary#7(MaterializeTemporaryExpr)  ;{{.*}} ctx 8
// CHECK-NEXT: goto -> B28
// CHECK:  B25
// CHECK-NEXT: expire Temporary#3(ImplicitCastExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B26
// CHECK:  B26
// CHECK-NEXT: expire Temporary#2(CallExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B27
// CHECK:  B27
// CHECK-NEXT: expire Temporary#1(MaterializeTemporaryExpr)  ;{{.*}} ctx 4
// CHECK-NEXT: goto -> B28
// CHECK:  B28
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}}
// CHECK-NEXT: goto -> B29
// CHECK:  B29
// CHECK-NEXT: %9 = call language __builtin_coro_frame  ;{{.*}} ctx 9
// CHECK-NEXT: %10 = call language __builtin_coro_free [%9]  ;{{.*}} ctx 9
// CHECK-NEXT: %11 = call language __builtin_coro_size  ;{{.*}} ctx 9
// CHECK-NEXT: call language operator delete [%10, %11]  ;{{.*}} ctx 9
// CHECK-NEXT: goto -> B32
// CHECK:  B30
// CHECK-NEXT: scopeend Local(__promise)  ;{{.*}} ctx 2
// CHECK-NEXT: goto -> B31
// CHECK:  B31
// CHECK-NEXT: %12 = call language __builtin_coro_frame  ;{{.*}} ctx 10
// CHECK-NEXT: %13 = call language __builtin_coro_free [%12]  ;{{.*}} ctx 10
// CHECK-NEXT: %14 = call language __builtin_coro_size  ;{{.*}} ctx 10
// CHECK-NEXT: call language operator delete [%13, %14]  ;{{.*}} ctx 10
// CHECK-NEXT: goto -> B33

