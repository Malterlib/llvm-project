// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A call through a pointer whose own declaration declares its parameters is judged as a call of a function declared so, whatever else the body does (W), and only by what is declared (C).
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
using namespace NMib::NConcurrency;
struct CD { int m_V = 0; };
struct CM { void f_K(DMibKeepsArgument CD const &_d); };
using FK = void (DMibKeepsArgument CD const &);
using PK = void (*)(DMibKeepsArgument CD const &);
struct S {
	void (*m_p)(DMibKeepsArgument CD const &);
	void (CM::*m_m)(DMibKeepsArgument CD const &);
	void a1() { CD L; m_p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
	void a2() { CD L; int n = 0; (void)n; m_p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
	void a3(CM &m) { CD L; (m.*m_m)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
	void a4(CM *m) { CD L; (m->*m_m)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
};
inline void (*g_p)(DMibKeepsArgument CD const &);
inline void (*g_a[2])(DMibKeepsArgument CD const &);
inline void (*g_v)(DMibKeepsArgument CD const *);
void b1() { CD L; g_p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b2() { CD L; (*g_p)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b3(void (*p)(DMibKeepsArgument CD const &)) { CD L; p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b4(FK *p) { CD L; p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b5(PK p) { CD L; p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b6(FK &p) { CD L; p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b7(S &s) { CD L; s.m_p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b8(S *s) { CD L; s->m_p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b9() { CD L; g_a[0](L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b10() { CD L; g_a[0](L); int n = 0; (void)n; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b11() { CD L; g_v(&L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b12(PK *pp) { CD L; (**pp)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b13(PK *pp) { CD L; (**pp)(L); int n = 0; (void)n; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b14(void (*p)(DMibKeepsArgument CD const &)) { p(CD()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only in what ends no later, or give what is kept a variable of its own
void b15(void (*const &p)(DMibKeepsArgument CD const &)) { CD L; p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
struct SP { static void (*ms_p)(DMibKeepsArgument CD const &); };
void b16() { CD L; SP::ms_p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b17(bool b, PK p, PK q) { CD L; (b ? p : q)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void b18(S s[2]) { CD L; s[1].m_p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
template <typename T> void b19(T const &) { CD L; g_p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
template void b19<int>(int const &);
void c1(void (*p)(CD const &)) { CD L; p(L); } // C
void c2(PK p) { static CD L; p(L); } // C
void c3(PK p) { extern CD g; p(g); } // C
void d1(PK p, CD const &_c) { p(_c); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void d2(PK p, CD const &_c) { int n = 0; (void)n; p(_c); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void d3(PK p, DMibKeepsArgument CD const &_c) { p(_c); } // C
void d4(void (*p)(DMibKeepsArgument CD const *), CD const *_c) { p(_c); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_c' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void fg_K(DMibKeepsArgument CD const &_d);
void d5(CD const &_c) { fg_K(_c); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void d6(CD const &_c) { g_p(_c); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
struct SD { PK m_p; void f(CD const &_c) { m_p(_c); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or in the object it is called on or makes: take it by pointer then and declare that parameter DMibKeepsArgument; no declaration says that it is kept anywhere else
inline void (*g_s)(DMibStaticStorage char const *);
void e1() { char L[2] = {}; g_s(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void e2(char const *_s) { g_s(_s); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
struct SS { void (*m_s)(DMibStaticStorage char const *); void f(char const *_s) { m_s(_s); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void e3(void (*p)(DMibStaticStorage char const *), char const *_s) { p(_s); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void e4(void (*p)(DMibStaticStorage char const *)) { p("a"); } // C
void g3(CM &m, void (CM::*q)(DMibKeepsArgument CD const &)) { CD L; (m.*q)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void g6b(FK &p) { CD L; p(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void g17b(bool b, PK p, PK q) { CD L; (b ? p : q)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void g5(CM &m, void (CM::*q)(DMibKeepsArgument CD const &)) { CD L; int n = 0; (void)n; (m.*q)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void g6(CM &m, void (CM::*q)(DMibKeepsArgument CD const &), CD const &_c) { (m.*q)(_c); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
void g7(void (CM::*q)(DMibKeepsArgument CD const &)) { CM L; static CD s; (L.*q)(s); } // C
struct CM2 { void (*f_S)(DMibStaticStorage char const *, char const *); };
void g8(CM2 &m, char const *s) { m.f_S("a", s); } // C
void g9(CM2 &m, char const *s) { m.f_S(s, "a"); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void g10(CM &m, void (CM::*q)(DMibStaticStorage char const *), char const *s) { (m.*q)(s); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
void g11(CM &m, void (CM::*q)(DMibStaticStorage char const *)) { (m.*q)("s"); } // C
void g12(PK *pp) { CD L; pp[1](L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void g13(PK *pp) { CD L; (*(pp + 1))(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void g14(PK p, PK q) { CD L; (p ?: q)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void g15(PK p, PK q) { CD L; (p = q)(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
struct CT { PK m_a[2]; PK CT::*m_pm; };
void g16(CT &t) { CD L; t.m_a[1](L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void g18(PK p) { [&] { CD L; p(L); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void g19(PK p) { auto f = [p] { CD L; p(L); }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
struct SB { PK m_p; int m_n; };
void h1(SB &s) { auto &[P, n] = s; CD L; P(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void h2(SB s) { auto [P, n] = s; CD L; P(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void h3(SB &s) { auto q = s.m_p; CD L; q(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void h4(SB &s) { auto &q = s.m_p; CD L; q(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void h5(PK (&t)[3]) { for (auto p : t) { CD L; p(L); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void h6(PK (&t)[3]) { for (auto &p : t) { CD L; p(L); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void h7(void (*p)(CD const &)) { auto q = p; CD L; q(L); } // C
void h8(PK p) { auto q = p; static CD L; q(L); } // C
void h9(PK p) { auto f = [q = p] { CD L; q(L); }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void h10(PK p) { static auto q = p; CD L; q(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void fg_K(DMibKeepsArgument CD const &_d);
void i1() { auto q = &fg_K; CD L; q(L); } // W where the pointer is made only
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'fg_K' is declared DMibKeepsArgument, which its callers rely on, but it is converted here to what carries no declaration (a pointer, a pointer to member, a type-erased callable), so a call through it is no longer judged as that declaration says; declare that parameter DMibKeepsArgument in the pointer's own declaration, 'void (*p)(DMibKeepsArgument T const &)', or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
