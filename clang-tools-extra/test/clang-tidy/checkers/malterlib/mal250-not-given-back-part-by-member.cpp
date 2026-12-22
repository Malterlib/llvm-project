// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// 6.6.5: a part of a DMibNotGivenBack holder that the holder's own member function gives to a callback or into another argument. The member
// function declares nothing of it, so a part may come out by every changeable way that the call has (R184): the callback is asked by its
// body, which may read it; an argument it can be written to, or a function that is only named, is a way out.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; }; inline CD const *g_pD; inline int const *g_pN; inline int g_n; void fg_Named(CD const &_d);
struct CFo { template <typename t_F> CFo(DMibKeepsArgument t_F &&_f) : m_p(new auto(_f)) {} void operator () (CD const &_d) const; void *m_p; };
struct CView { CD const *m_p; };
struct CHolder { CD m_a[4]; CFo m_f; CD const *m_pOther; CHolder(CHolder const &); ~CHolder(); template <typename t_F> void f_All(DMibRunsGivenFunctionInPlace t_F &&_f) { for (auto &d : m_a) { _f(d); } } void f_AllPlain(void (*_f)(CD const &)); void f_AllObject(CFo const &_f) const; void f_First(CD const *&_o); void f_FirstTo(CD const **_o); void f_View(CView &_o); void f_Count(int &_o); void f_Value(CD &_o); };
int a01(DMibNotGivenBack CHolder &_k) { _k.f_All([](CD &_d) { g_pD = &_d; }); return 0; } // W the part's address is stored
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'a01' is declared not to give back what '_k' is given (DMibNotGivenBack)
int a02(DMibNotGivenBack CHolder &_k) { _k.f_All([](auto &_d) { g_pD = &_d; }); return 0; } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'a02' is declared not to give back what '_k' is given (DMibNotGivenBack)
int a03(DMibNotGivenBack CHolder &_k) { _k.f_All([](CD &_d) { g_pN = &_d.m_V; }); return 0; } // W a member of the part
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'a03' is declared not to give back what '_k' is given (DMibNotGivenBack)
int a04(DMibNotGivenBack CHolder &_k) { CD *p = nullptr; _k.f_All([&](CD &_d) { p = &_d; }); g_pD = p; return 0; } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'a04' is declared not to give back what '_k' is given (DMibNotGivenBack)
CD const *a05(DMibNotGivenBack CHolder &_k) { CD *p = nullptr; _k.f_All([&](CD &_d) { p = &_d; }); return p; } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'a05' is declared not to give back what '_k' is given (DMibNotGivenBack)
int a06(DMibNotGivenBack CHolder &_k) { auto l = [](CD &_d) { g_pD = &_d; }; _k.f_All(l); return 0; } // W named
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'a06' is declared not to give back what '_k' is given (DMibNotGivenBack)
int a07(DMibNotGivenBack CHolder *_k) { _k->f_All([](CD &_d) { g_pD = &_d; }); return 0; } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'a07' is declared not to give back what '_k' is given (DMibNotGivenBack)
int a08(DMibNotGivenBack CHolder &_k) { auto &r = _k; r.f_All([](CD &_d) { g_pD = &_d; }); return 0; } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'a08' is declared not to give back what '_k' is given (DMibNotGivenBack)
int a09(DMibNotGivenBack CHolder &_k) { _k.f_AllPlain(fg_Named); return 0; } // W a function only named
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'a09' is declared not to give back what '_k' is given (DMibNotGivenBack)
int b01(DMibNotGivenBack CHolder &_k) { _k.f_First(g_pD); return 0; } // W a pointer it writes
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'b01' is declared not to give back what '_k' is given (DMibNotGivenBack)
int b02(DMibNotGivenBack CHolder &_k) { CD const *p; _k.f_First(p); g_pD = p; return 0; } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'b02' is declared not to give back what '_k' is given (DMibNotGivenBack)
int b03(DMibNotGivenBack CHolder &_k) { _k.f_FirstTo(&g_pD); return 0; } // W by a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'b03' is declared not to give back what '_k' is given (DMibNotGivenBack)
int b04(DMibNotGivenBack CHolder &_k) { CView v{nullptr}; _k.f_View(v); g_pD = v.m_p; return 0; } // W an object that can refer to it
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'b04' is declared not to give back what '_k' is given (DMibNotGivenBack)
int c01(DMibNotGivenBack CHolder &_k) { _k.f_All([](CD &_d) { g_n = _d.m_V; }); return 0; } // C it only reads
int c02(DMibNotGivenBack CHolder &_k) { int n = 0; _k.f_All([&](auto &_d) { n += _d.m_V; }); return n; } // C a number
int c03(DMibNotGivenBack CHolder &_k) { _k.f_All([](CD &_d) { _d.m_V = 1; }); return 0; } // C written to
int c04(DMibNotGivenBack CHolder &_k) { int n; _k.f_Count(n); return n; } // C a number comes out
int c05(DMibNotGivenBack CHolder &_k) { CD d; _k.f_Value(d); return d.m_V; } // C a value that refers to nothing
int c06(DMibNotGivenBack CHolder &_k) { CD *p = nullptr; _k.f_All([&](CD &_d) { p = &_d; }); return p ? p->m_V : 0; } // C a local that stays
// The same at every depth: a callback that hands the part on.
struct COuter { CHolder m_Inner; CFo m_f; COuter(COuter const &); ~COuter(); template <typename t_F> void f_All(DMibRunsGivenFunctionInPlace t_F &&_f) { _f(m_Inner); } }; void fg_Keep(DMibKeepsArgument CFo &&_f); template <typename t_F> void fg_Run(DMibRunsGivenFunctionInPlace t_F &&_f) { _f(); }
int d01(DMibNotGivenBack COuter &_k) { _k.f_All([](CHolder &_i) { _i.f_All([](CD &_d) { g_pD = &_d; }); }); return 0; } // W by a second callback
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'd01' is declared not to give back what '_k' is given (DMibNotGivenBack),{{.*}}
int d02(DMibNotGivenBack COuter &_k) { _k.f_All([](auto &_i) { _i.f_All([](auto &_d) { g_pN = &_d.m_V; }); }); return 0; } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'd02' is declared not to give back what '_k' is given (DMibNotGivenBack),{{.*}}
int d03(DMibNotGivenBack COuter &_k) { _k.f_All([](CHolder &_i) { _i.f_First(g_pD); }); return 0; } // W into an argument
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'd03' is declared not to give back what '_k' is given (DMibNotGivenBack),{{.*}}
int d04(DMibNotGivenBack COuter &_k) { _k.f_All([](CHolder &_i) { _i.f_AllPlain(fg_Named); }); return 0; } // W a function only named
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'd04' is declared not to give back what '_k' is given (DMibNotGivenBack),{{.*}}
int d05(DMibNotGivenBack COuter &_k) { _k.f_All([](CHolder &_i) { fg_Run([&] { g_pD = &_i.m_a[1]; }); }); return 0; } // W in a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'd05' is declared not to give back what '_k' is given (DMibNotGivenBack),{{.*}}
int d06(DMibNotGivenBack COuter &_k) { _k.f_All([](CHolder &_i) { fg_Keep([&_i](CD const &) { g_n = _i.m_a[0].m_V; }); }); return 0; } // W in a closure that is kept
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'd06' is declared not to give back what '_k' is given (DMibNotGivenBack),{{.*}}
int d07(DMibNotGivenBack COuter &_k) { _k.f_All([](CHolder &_i) { _i.f_All([](CD &_d) { g_n += _d.m_V; }); }); return 0; } // C it only reads
int d08(DMibNotGivenBack COuter &_k) { _k.f_All([](CHolder &_i) { _i.f_Count(g_n); }); return 0; } // C a number
int d09(DMibNotGivenBack COuter &_k) { _k.f_All([](CHolder &_i) { fg_Run([&] { g_n = _i.m_a[1].m_V; }); }); return 0; } // C a closure in place reads
