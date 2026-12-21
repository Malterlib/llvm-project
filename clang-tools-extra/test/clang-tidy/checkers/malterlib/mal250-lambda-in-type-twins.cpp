// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A lambda body clang's parent map doesn't reach (written in a type: an alias template, a default template argument; what a
// precompiled header instantiated) is judged exactly as the same body in a plain function (each pair below, the plain one
// first). clang's parent map is given what lies within it (ParentMapContext::addUnreachedDecl), so its edges are clang's own:
// what is in a catch handler and what follows a throw are reached, so what is wrong there is reported; code that never runs
// (the operand of a builtin that evaluates nothing, a generic lambda never called) is silent. The lambdas written in it are
// judged as anywhere: one called in place is part of the body (its captures are what the body gave them), in a default
// template argument too. A lambda that clang leaves dependent, one in a member function of a local class of such a body, which
// clang can't generate code for, is refused. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency;
void fg_Need(DMibStaticStorage char const *_p);
void fg_Throw();
struct SV { char const *m; };

int p1() { char L = 0; try { fg_Throw(); } catch (...) { fg_Need(&L); } return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
template <class T = decltype([] { char L = 0; try { fg_Throw(); } catch (...) { fg_Need(&L); } return 0; })> void q1() { T{}(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void c1() { q1(); }
int p2() { char L = 0; try { try { fg_Throw(); } catch (...) { fg_Need(&L); throw; } } catch (...) {} return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
template <class T> using q2 = decltype([] { char L = 0; try { try { fg_Throw(); } catch (...) { fg_Need(&L); throw; } } catch (...) {} return 0; }); // W
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void c2() { (void)q2<int>{}(); }
int p3() { char L = 0; char const *v = nullptr; try { throw SV{&L}; } catch (SV const &x) { v = x.m; } fg_Need(v); return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
template <class T> using q3 = decltype([] { char L = 0; char const *v = nullptr; try { throw SV{&L}; } catch (SV const &x) { v = x.m; } fg_Need(v); return 0; }); // W
// CHECK-MESSAGES: :[[@LINE-1]]:145: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void c3() { (void)q3<int>{}(); }
int p4() { char L = 0; (void)__builtin_constant_p(([&] { fg_Need(&L); }(), 1)); return 0; } // C: never evaluated
template <class T> using q4 = decltype([] { char L = 0; (void)__builtin_constant_p(([&] { fg_Need(&L); }(), 1)); return 0; }); // C
void c4() { (void)q4<int>{}(); }
int p5() { char L = 0; __builtin_assume(([&] { fg_Need(&L); }(), true)); return 0; } // C: never evaluated
template <class T> using q5 = decltype([] { char L = 0; __builtin_assume(([&] { fg_Need(&L); }(), true)); return 0; }); // C
void c5() { (void)q5<int>{}(); }
int p6() { char L = 0; auto l = [&](auto) { fg_Need(&L); }; (void)l; return 0; } // C: never instantiated
template <class T> using q6 = decltype([] { char L = 0; auto l = [&](auto) { fg_Need(&L); }; (void)l; return 0; }); // C
void c6() { (void)q6<int>{}(); }
char const gc_C = 0;
int p7() { char const *ct = &gc_C; auto l = [ct] { fg_Need(ct); }; l(); return 0; } // C: the copy holds what is static
template <class T> using q7 = decltype([] { char const *ct = &gc_C; auto l = [ct] { fg_Need(ct); }; l(); return 0; }); // C
void c7() { (void)q7<int>{}(); }
int p8() { char L = 0; auto l = [&] { fg_Need(&L); }; l(); return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
template <class T = decltype([] { char L = 0; auto l = [&] { fg_Need(&L); }; l(); return 0; })> void q8() { T{}(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void c8() { q8(); }
template <class T> using q9 = decltype([] { struct K { static void f() { auto l = [] { char L = 0; fg_Need(&L); }; l(); } }; K::f(); return 0; }); // W: refused
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'f' is not analysed by the malterlib checks because it uses an expression that depend{{.*}}
void c9() { (void)q9<int>{}(); }
template <class T> using q10 = decltype([] { struct K { static void f() { auto Result = []() -> TCFuture<int> { char L = 0; fg_Need(&L); co_return 0; }(); } }; K::f(); return 0; }); // W: refused
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'f' is not analysed by the malterlib checks because it uses a lambda that clang leave{{.*}}
void c10() { (void)q10<int>{}(); }
