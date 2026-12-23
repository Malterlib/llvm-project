// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The declaration a text advises is one that is read where the text says: each advice (T), and the caller judged once it is followed (F).
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
using namespace NMib::NConcurrency;
struct CD { int m_V = 0; };
inline CD const *g_p;
void fg_K(DMibKeepsArgument CD const &_d);
CD const *fg_P(DMibReturnsPart() CD const &_d);
struct CM { void f_K(DMibKeepsArgument CD const &_d); };
namespace t1 { void f() { void (*p)(CD const &) = &fg_K; (void)p; } } // T
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'fg_K' is declared DMibKeepsArgument, which its callers rely on, but it is converted here to what carries no declaration (a pointer, a pointer to member, a type-erased callable), so a call through it is no longer judged as that declaration says; declare that parameter DMibKeepsArgument in the pointer's own declaration, 'void (*p)(DMibKeepsArgument T const &)', or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
namespace f1 { void f() { void (*p)(DMibKeepsArgument CD const &) = &fg_K; CD L; p(L); } } // F
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
namespace f2 { void f(CM &m) { void (CM::*p)(DMibKeepsArgument CD const &) = &CM::f_K; CD L; (m.*p)(L); } } // F
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
namespace t2 { void f() { CD const *(*p)(CD const &) = &fg_P; (void)p; } } // T
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'fg_P' is declared DMibReturnsPart, which its callers rely on, but it is converted here to what carries no declaration (a pointer, a pointer to member, a type-erased callable), so a call through it is no longer judged as that declaration says; call it directly, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
namespace t3 { void h(CD const &_d) { g_p = &_d; } } // T
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_d' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or declare the parameter DMibKeepsArgument
namespace f3 { void h(DMibKeepsArgument CD const &_d) { g_p = &_d; } void f() { CD L; h(L); } } // F
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
namespace t4 { template <typename T> void h(T const &_d) { g_p = &_d; } void f() { h(*g_p); } } // T
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_d' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or keep a copy of it, or take it by pointer and declare that parameter DMibKeepsArgument (by reference to a type that names a template parameter, the declaration says only that what a copy of it refers to is kept)
namespace f4 { template <typename T> void h(DMibKeepsArgument T const *_d) { g_p = _d; } void f() { CD L; h(&L); } } // F
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
namespace t5 { struct S { CD const *m_p; void f_K(CD const &_d) { m_p = &_d; } }; } // T
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_d' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or in the object it is called on or makes: take it by pointer then and declare that parameter DMibKeepsArgument; no declaration says that it is kept anywhere else
namespace f5 { struct S { CD const *m_p; void f_K(DMibKeepsArgument CD const *_d) { m_p = _d; } }; inline S g_s; void f() { CD L; g_s.f_K(&L); } } // F
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
namespace t6 { struct S { CD const *m_p; void f_K(CD const *_d) { m_p = _d; } }; } // T
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_d' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or in the object it is called on or makes, and declare the parameter DMibKeepsArgument then; no declaration says that it is kept anywhere else
namespace t7 { struct S { CD const *m_p; S(CD const &_d) { m_p = &_d; } }; } // T
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_d' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or in the object it is called on or makes: take it by pointer then and declare that parameter DMibKeepsArgument; no declaration says that it is kept anywhere else
namespace t8 { inline auto g_l = [](CD const &_d) { g_p = &_d; }; } // T
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_d' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or take it by pointer and declare that parameter DMibKeepsArgument
namespace f8 { inline auto g_l = [](DMibKeepsArgument CD const *_d) { g_p = _d; }; void f() { CD L; g_l(&L); } } // F
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
namespace t9 { struct B { virtual void f_K(CD const *_d); }; struct S : B { CD const *m_p; void f_K(CD const *_d) override { m_p = _d; } }; } // T
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: '_d' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be read after the call, given to a parameter declared DMibKeepsArgument, or captured by a closure that leaves); keep it only in local variables, or in the object it is called on or makes, and declare the parameter DMibKeepsArgument then; no declaration says that it is kept anywhere else; declare the same parameter of 'f_K', which it overrides, too
namespace f9 { struct B { virtual void f_K(DMibKeepsArgument CD const *_d); }; struct S : B { CD const *m_p; void f_K(DMibKeepsArgument CD const *_d) override { m_p = _d; } }; void f(B &_b) { CD L; _b.f_K(&L); } } // F
// CHECK-MESSAGES: :[[@LINE-1]]:206: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
