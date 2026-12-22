// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What the call of a closure in place gives is what its body returns (3.3.4). Of an object the closure captured, by copy, by reference
// or in an init capture, that is what the object holds: the local a keeper was given, never the closure or its copy of the keeper.
// Through a function that runs the callable in place it is judged at the call, whatever const the parameter has, never in the
// function that gives it on. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
struct CD { int m_V = 0; };
struct CView { CD const *m_p = nullptr; };
struct CKeeper { CKeeper(DMibKeepsArgument CD const &_D) : m_p(&_D) {} CD const *m_p; };
void fg_UseP(CD const *_p);
inline CD const *g_pD;
inline int const *g_p;
void f_h1() { CD L; CKeeper K(L); auto f = [K] { return K.m_p; }; g_pD = f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_h2() { CD L; CKeeper K(L); auto f = [&] { return K.m_p; }; g_pD = f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_h3() { CD L; CKeeper K(L); auto f = [k = K] { return k.m_p; }; g_pD = f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_h4() { CD L; CKeeper K(L); auto f = [k = CKeeper(L)] { return k.m_p; }; g_pD = f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_h5() { CD L; CKeeper K(L); auto f = [K]() -> CKeeper const & { return K; }; g_pD = f().m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'K' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_h7() { CD L; CKeeper K(L); auto f = [K] { return K.m_p; }; auto g = [&] { return f(); }; g_pD = g(); } // W through another closure
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
CD const *f_h8() { CD L; CKeeper K(L); auto f = [K] { return K.m_p; }; return f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
void f_h9() { CD L; CView V{&L}; auto f = [V] { return V.m_p; }; g_pD = f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_i1() { static CD s_D; CKeeper K(s_D); auto f = [K] { return K.m_p; }; g_pD = f(); } // C the keeper given a static
void f_i2() { CD L; CKeeper K(L); auto f = [K] { return K.m_p; }; fg_UseP(f()); } // C only read
void f_i3() { static CD s_D; CKeeper K(s_D); auto f = [&] { return K.m_p; }; g_pD = f(); } // C
void f_i4() { static CD s_D; CKeeper K(s_D); auto f = [k = K] { return k.m_p; }; g_pD = f(); } // C
// Whatever way it comes out of what was captured or given: only a result proven not to does not refer to it.
struct CTwo { CKeeper m_k; int m_i = 0; };
struct CDerived : CKeeper { CDerived(DMibKeepsArgument CD const &_D) : CKeeper(_D) {} };
inline CD g_D;
int fg_Count(CD const &_D);
void f_k01() { CD L; CKeeper K(L); auto f = [K] { auto *p = K.m_p; return p; }; g_pD = f(); } // W through a local of the closure
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'f' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_k02() { CD L; CKeeper K(L); auto f = [K] { auto &r = K; return r.m_p; }; g_pD = f(); } // W a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'f' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_k03() { CD L; CKeeper K(L); auto f = [K] { auto [p] = K; return p; }; g_pD = f(); } // W a binding
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'f' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_k04() { CD L; CKeeper K(L); auto f = [&](CKeeper const &x) { return x.m_p; }; g_pD = f(K); } // W its parameter
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'K' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:93: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:93: warning: 'f' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_k05() { CD L; CTwo T{CKeeper(L), 0}; auto f = [T] { return T.m_k.m_p; }; g_pD = f(); } // W a member of what it captured
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'f' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_k06() { CD L; CDerived D(L); auto f = [D] { return D.m_p; }; g_pD = f(); } // W a base
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'f' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_k07() { CD L; CKeeper T[2] = {CKeeper(L), CKeeper(g_D)}; auto f = [&] { return T[0].m_p; }; g_pD = f(); } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'T' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:107: warning: 'f' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_k08() { CD L; CKeeper *K = new CKeeper(L); auto f = [K] { return K->m_p; }; g_pD = f(); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:91: warning: 'f' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_k09() { CD L; auto f = [&] { return &g_D; }; g_pD = f(); (void)L; } // C a global
void f_k10() { CD L; CKeeper K(L); auto f = [K] { return K.m_p != nullptr; }; g_D.m_V = f(); } // C no view
void f_k11() { CD L; auto f = [&] { return fg_Count(L); }; g_D.m_V = f(); } // C a number
// What a closure writes into the object isn't what the body around put there: any call's result again.
struct CKeeps { CKeeps(); void f_Set(DMibKeepsArgument CD const &_D); CD const *m_p; };
void f_l1() { CD L; CView V; auto f = [&] { V.m_p = &L; return V.m_p; }; g_pD = f(); } // W stored and given in one
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: 'V' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:81: warning: 'f' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_l2() { CD L; CView V; auto s = [&] { V.m_p = &L; }; s(); auto f = [&] { return V.m_p; }; g_pD = f(); } // W stored by another closure
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'V' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:104: warning: 'f' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_l4() { CD L; CKeeps K; auto f = [&] { K.f_Set(L); return K.m_p; }; g_pD = f(); } // W kept in the closure
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'K' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:82: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:82: warning: 'f' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_l5() { CD L; CView V; auto s = [&](CView &x) { x.m_p = &L; }; s(V); auto f = [&] { return V.m_p; }; g_pD = f(); } // W by a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'V' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:115: warning: 'f' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_l6() { CD L; CView V; V.m_p = &L; auto f = [&] { return V.m_p; }; g_pD = f(); } // W stored in the body itself
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_l7() { CD L; CView V; V.m_p = &g_D; auto f = [&] { return V.m_p; }; g_pD = f(); (void)L; } // C
inline NMib::NFunction::TCFunction<void ()> g_fKept;
void fg_KeepClosure(DMibKeepsArgument NMib::NFunction::TCFunction<void ()> &&_f);
void f_j1() { CD L; auto l = [&] { return &L; }; g_fKept = [p = l()] { (void)p; }; } // W the result captured by a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_j2() { CD L; auto l = [&]() -> CD & { return L; }; fg_KeepClosure([&r = l()] { (void)r; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void f_j3() { static CD s_D; auto l = [&] { return &s_D; }; g_fKept = [p = l()] { (void)p; }; } // C
template <typename F> decltype(auto) fg_IC(DMibRunsGivenFunctionInPlace F const &_f) { return _f(); } // W for f_ic38, whose closure gives what another such call gives: not proven, so a view of the callable too
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_f' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
template <typename F> decltype(auto) fg_IV(DMibRunsGivenFunctionInPlace F _f) { return _f(); }
template <typename F> decltype(auto) fg_II(DMibRunsGivenFunctionInPlace F &&_f) { return _f(); }
template <typename F> int const &fg_IR(DMibRunsGivenFunctionInPlace F const &_f) { return _f(); }
template <typename F> decltype(auto) fg_IP(DMibRunsGivenFunctionInPlace F const *_f) { return (*_f)(); } // W a pointer to the callable is not followed yet (R15)
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'fg_IP' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), bu{{.*}}
struct CM { template <typename F> decltype(auto) f_IC(DMibRunsGivenFunctionInPlace F const &_f) const { return _f(); } };
void f_ic01(int const &_c) { g_p = &fg_IC([&]() -> int const & { return _c; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
int const &f_ic02(int const &_c) { return fg_IC([&]() -> int const & { return _c; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
int const &f_ic03() { int L = 0; return fg_IC([&]() -> int const & { return L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
void f_ic04() { int L = 0; g_p = &fg_IC([&]() -> int const & { return L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
int const &f_ic05() { int L = 0; return fg_IV([&]() -> int const & { return L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
int const &f_ic06(int const &_c) { return fg_IV([&]() -> int const & { return _c; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
int const &f_ic07() { int L = 0; return fg_II([&]() -> int const & { return L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
void f_ic08() { int L = 0; g_p = &fg_II([&]() -> int const & { return L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
int const &f_ic09() { int L = 0; return fg_IR([&]() -> int const & { return L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
int const *f_ic10() { int L = 0; return fg_IC([&] { return &L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
void f_ic11() { int L = 0; g_p = fg_IC([&] { return &L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
int const *f_ic12() { int L = 0; return fg_IV([&] { return &L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
void f_ic13() { int L = 0; g_p = fg_IC([p = &L] { return p; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void f_ic14() { int L = 0; g_p = fg_IV([p = &L] { return p; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
int f_ic15() { int L = 0; return fg_IC([&]() -> int const & { return L; }); } // C
int const &f_ic16() { int L = 0; auto l = [&]() -> int const & { return L; }; return fg_IC(l); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
int const &f_ic34() { int L = 0; auto l = [&]() -> int const & { return L; }; return fg_IP(&l); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
int const &f_ic36() { int L = 0; return CM().f_IC([&]() -> int const & { return L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
int const &f_ic37() { int L = 0; auto l = [&]() -> int const & { return L; }; return fg_IC([&]() -> int const & { return l(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
int const &f_ic38(int const &_c) { return fg_IC([&]() -> int const & { return fg_IC([&]() -> int const & { return _c; }); }); } // W nested
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void f_ic39() { static int const *s; int L = 0; s = &fg_IC([&]() -> int const & { return L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
int f_ic40() { int L = 0; int const &r = fg_IC([&]() -> int const & { return L; }); return r; } // C
