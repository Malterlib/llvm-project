// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// How the pointer that is called is found (CalledPointers.cpp): through each way to spell its value, to the declaration it is read out of, else by the type the value is written with. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
using namespace NMib::NConcurrency;
struct CD { int m_V = 0; };
struct CM { void f_K(DMibKeepsArgument CD const &_d); void f_N(CD const &_d); };
#define KEEP DMibKeepsArgument
using PK = void (*)(KEEP CD const &); using FK = void (KEEP CD const &); using PN = void (*)(CD const &); using MK = void (CM::*)(KEEP CD const &);
template <typename T> using TPK = void (*)(KEEP T const &); template <typename T> struct TH { using P = void (*)(KEEP T const &); P m_p; void (*m_q)(KEEP T const &); };
template <typename T> T &&fg_Move(T &_v) noexcept { return static_cast<T &&>(_v); }
struct SB { PK m_p; PN m_n; PK m_a[2]; MK m_m; }; inline PK g_p; inline PK g_a[4]; inline PN g_n; PK fg_Get(); SB &fg_Sb(); bool fg_B(); inline CD g_c;
struct CConv { PK m_p; operator PK () const; }; struct CX { void f(this CX &self, KEEP CD const &_d); void g(this CX &self, CD const &_d); }; using PX = void (*)(CX &, KEEP CD const &); using PX0 = void (*)(KEEP CX &, CD const &); using P2 = void (*)(CD const &, KEEP CD const &, int); using MK2 = void (CM::*)(CD const &, KEEP CD const &); using PV = void (*)(KEEP CD const *);
struct CVec { PK *begin(); PK *end(); PK &operator [] (int); }; struct CTl { PK m_a; }; void fg_KD(KEEP CD const &); void fg_ND(CD const &);
using PS = void (*)(DMibStaticStorage char const *);
struct SS2 { PS m_p; }; void fg_TakeN(PN p); void fg_KD2(KEEP CD const &);
void z_p(PS p, char const *_s) { auto l = [] { }; l(); p(_s); } // W z_p
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void zc_p(PS p) { auto l = [] { }; l(); p("x"); } // C zc_p
void y_p(PK p, CD const &_c) { int n = 0; (void)n; static CD const *s; s = nullptr; p(_c); } // W y_p
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void yc_p(PK p) { static CD s; int n = 0; (void)n; p(s); } // C yc_p
void z_static(PS p, char const *_s) { auto l = [] { }; l(); static_cast<PS>(p)(_s); } // W z_static
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void zc_static(PS p) { auto l = [] { }; l(); static_cast<PS>(p)("x"); } // C zc_static
void y_static(PK p, CD const &_c) { int n = 0; (void)n; static CD const *s; s = nullptr; static_cast<PK>(p)(_c); } // W y_static
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void yc_static(PK p) { static CD s; int n = 0; (void)n; static_cast<PK>(p)(s); } // C yc_static
void z_cstyle(PS p, char const *_s) { auto l = [] { }; l(); ((PS)p)(_s); } // W z_cstyle
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void zc_cstyle(PS p) { auto l = [] { }; l(); ((PS)p)("x"); } // C zc_cstyle
void y_cstyle(PK p, CD const &_c) { int n = 0; (void)n; static CD const *s; s = nullptr; ((PK)p)(_c); } // W y_cstyle
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void yc_cstyle(PK p) { static CD s; int n = 0; (void)n; ((PK)p)(s); } // C yc_cstyle
void z_brace(PS p, char const *_s) { auto l = [] { }; l(); PS{p}(_s); } // W z_brace
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void zc_brace(PS p) { auto l = [] { }; l(); PS{p}("x"); } // C zc_brace
void y_brace(PK p, CD const &_c) { int n = 0; (void)n; static CD const *s; s = nullptr; PK{p}(_c); } // W y_brace
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void yc_brace(PK p) { static CD s; int n = 0; (void)n; PK{p}(s); } // C yc_brace
void z_func(PS p, char const *_s) { auto l = [] { }; l(); (PS(p))(_s); } // W z_func
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void zc_func(PS p) { auto l = [] { }; l(); (PS(p))("x"); } // C zc_func
void y_func(PK p, CD const &_c) { int n = 0; (void)n; static CD const *s; s = nullptr; (PK(p))(_c); } // W y_func
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void yc_func(PK p) { static CD s; int n = 0; (void)n; (PK(p))(s); } // C yc_func
void z_stmt(PS p, char const *_s) { auto l = [] { }; l(); ({ p; })(_s); } // W z_stmt
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void zc_stmt(PS p) { auto l = [] { }; l(); ({ p; })("x"); } // C zc_stmt
void y_stmt(PK p, CD const &_c) { int n = 0; (void)n; static CD const *s; s = nullptr; ({ p; })(_c); } // W y_stmt
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void yc_stmt(PK p) { static CD s; int n = 0; (void)n; ({ p; })(s); } // C yc_stmt
void z_const(PS p, char const *_s) { auto l = [] { }; l(); const_cast<PS const &>(p)(_s); } // W z_const
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void zc_const(PS p) { auto l = [] { }; l(); const_cast<PS const &>(p)("x"); } // C zc_const
void y_const(PK p, CD const &_c) { int n = 0; (void)n; static CD const *s; s = nullptr; const_cast<PK const &>(p)(_c); } // W y_const
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void yc_const(PK p) { static CD s; int n = 0; (void)n; const_cast<PK const &>(p)(s); } // C yc_const
void z_rein(PS p, char const *_s) { auto l = [] { }; l(); reinterpret_cast<PS>(p)(_s); } // W z_rein
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void zc_rein(PS p) { auto l = [] { }; l(); reinterpret_cast<PS>(p)("x"); } // C zc_rein
void y_rein(PK p, CD const &_c) { int n = 0; (void)n; static CD const *s; s = nullptr; reinterpret_cast<PK>(p)(_c); } // W y_rein
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void yc_rein(PK p) { static CD s; int n = 0; (void)n; reinterpret_cast<PK>(p)(s); } // C yc_rein
void z_condcast(PS p, char const *_s) { auto l = [] { }; l(); (fg_B() ? static_cast<PS>(p) : p)(_s); } // W z_condcast
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void zc_condcast(PS p) { auto l = [] { }; l(); (fg_B() ? static_cast<PS>(p) : p)("x"); } // C zc_condcast
void y_condcast(PK p, CD const &_c) { int n = 0; (void)n; static CD const *s; s = nullptr; (fg_B() ? static_cast<PK>(p) : p)(_c); } // W y_condcast
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void yc_condcast(PK p) { static CD s; int n = 0; (void)n; (fg_B() ? static_cast<PK>(p) : p)(s); } // C yc_condcast
void a04(PK p) { CD L; fg_Move(p)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a04b(void (*p)(KEEP CD const &)) { CD L; fg_Move(p)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a09() { CD L; fg_Get()(L); } // W the result's type
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a11(CConv &c) { CD L; c(L); } // W a conversion function's
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a16(PK p) { CD L; auto q{p}; q(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a17(PK p) { CD L; decltype(p) q = p; q(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a17b(void (*p)(KEEP CD const &)) { CD L; decltype(p) q = p; q(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a20(CVec &v) { CD L; for (auto q : v) q(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a22(CVec &v) { CD L; v[1](L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a26(TPK<CD> p) { CD L; p(L); } // W an alias template
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a26b(TPK<CD> p) { static CD s; p(s); } // C
void a27() { TPK<CD> q = fg_KD; CD L; q(L); } // W where it is called: the conversion loses nothing
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a34(PK (&a)[2]) { CD L; auto [p, q] = a; q(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a35(PK (&a)[2]) { CD L; auto &[p, q] = a; q(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a40(void *v) { CD L; reinterpret_cast<PK>(v)(L); } // W by the cast's type
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a41() { CD L; static_cast<void (*)(KEEP CD const &)>(g_n)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a42(PK p) { CD L; static_cast<PN>(p)(L); } // W what is cast is declared
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a43(PN p) { CD L; static_cast<PN>(p)(L); } // C
void a44(PK p) { CD L; _Generic(1, int: p, default: p)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a45(PK p) { CD L; __builtin_choose_expr(1, p, 0)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a46(PK p) { CD L; (PK[]){p, p}[1](L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a47(PK p, PN n, bool b) { CD L; (b ? n : static_cast<PK>(n))(L); } // W one arm
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a48(CM &m, MK q) { CD L; (m.*static_cast<MK>(q))(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a49(CM &m, MK q) { CD L; (m.*({ q; }))(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a50(CM &m, MK q) { CD L; (m.*(fg_B() ? q : q))(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a52(void (^b)(KEEP CD const &)) { CD L; b(L); } // C a block: its body is judged
void a53(PK p, PN q) { CD L; auto r = q; r = p; r(L); } // C r isn't declared: not told here
void a54(CM &m, MK q) { CM M; static CD s; (M.*q)(s); } // C the object is given to no parameter
using P0 = void (*)(CD const &, CD const &); using PA = void (*)(DMibKeepsArgument CD const &, CD const &); using PB = void (*)(CD const &, DMibKeepsArgument CD const &);
inline PA g_pa; inline P0 g_n0; P0 fg_M(DMibReturnsPart() P0 a = fg_B() ? (P0)g_pa : g_n0); inline CD g_c2;
void c1() { CD L; static_cast<PB>(fg_M())(g_c2, L); } // W one of the two declares nothing: what it is cast to is asked
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void c2() { CD L; static_cast<PB>(fg_M())(L, g_c2); } // W the other declares it
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void c3() { auto q = fg_B() ? (P0)g_pa : g_n0; CD L; static_cast<PB>(q)(g_c2, L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void c4() { CD L; static_cast<PB>(g_pa)(g_c2, L); } // C it is declared so
void d1() { CD L; static_cast<PA>(static_cast<PB>(g_n0))(L, g_c2); } // W two casts that contradict each other: both are believed
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void d2() { CD L; static_cast<PA>(static_cast<PB>(g_n0))(g_c2, L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void d3() { CD L; static_cast<PA>(static_cast<PB>(g_n0))(g_c2, g_c2); (void)L; } // C
void d4() { CD L; static_cast<P0>(static_cast<PB>(g_n0))(g_c2, L); } // W one that says nothing takes nothing away
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
P0 fg_N(DMibReturnsPart() P0 a = static_cast<PB>(g_n0)); inline auto g_q = fg_N();
void d5() { CD L; static_cast<PA>(fg_N())(L, g_c2); } // W a cast in what is given back and one around it
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void d6() { CD L; static_cast<PA>(g_q)(L, g_c2); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void d7() { CD L; static_cast<PA>(g_q)(g_c2, L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
