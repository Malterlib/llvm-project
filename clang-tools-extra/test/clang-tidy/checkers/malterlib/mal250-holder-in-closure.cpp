// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A local holder in the body of a closure ends before what the closure captured, and before the
// locals of the maker its captures, parameters and results name (7.5.2). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
struct CD { int m_V = 0; ~CD(); int f_Get() const; }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); ~CFo(); void operator () () const; void *m_p; };
struct CV { CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo m_f; }; inline CV g_V;
void c1() { CD L; auto f = [c = L] { CV H([&] { (void)c.f_Get(); }); }; f(); } // C the capture lives while the body runs
void c2() { CD L; auto f = [&, c = L] { CV H; H.f_Insert([&] { (void)c.f_Get(); }); H.f_Run(); }; f(); } // W known false until 7.2.1g, a holder of a closure's own, by trust in its undeclared destructor (the pushed head misses it, as it does where the destructor gives it out)
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'c' ends with its scope, but a view of it (its address, a re{{.*}}
void c4() { CD L; auto f = [L] { CV H; H.f_Insert([&] { (void)L.f_Get(); }); }; f(); } // W known false until 7.2.1g, a holder of a closure's own, by trust in its undeclared destructor (the pushed head misses it, as it does where the destructor gives it out): a plain copy
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c5() { CD L; auto f = [c = L] { auto g = [&] { CV H; H.f_Insert([&] { (void)c.f_Get(); }); }; g(); }; f(); } // W known false until 7.2.1g, a holder of a closure's own, by trust in its undeclared destructor (the pushed head misses it, as it does where the destructor gives it out): nested
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'c' ends with its scope, but a view of it (its address, a re{{.*}}
void w1() { CD L; CV H; { auto f = [&, c = L] { H.f_Insert([&] { (void)c.f_Get(); }); }; f(); } } // W the holder outlives the closure
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'c' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'c' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w2() { CD L; auto f = [&, c = L] { g_V.f_Insert([&] { (void)c.f_Get(); }); }; f(); } // W a global
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'c' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'c' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w3() { CD L; auto f = [&, c = L] { CV H; H.f_Insert([&] { (void)c.f_Get(); }); g_V = H; }; f(); } // W which leaves
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'c' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w4() { CD L; auto f = [&, c = L] { static CV H([&] { (void)c.f_Get(); }); }; f(); } // W a static
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'c' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: 'c' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w5() { CD L; auto f = [&](CV &_H) { auto g = [&, c = L] { _H.f_Insert([&] { (void)c.f_Get(); }); }; g(); }; CV H; f(H); } // W the holder is the makers
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'c' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:77: warning: 'c' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
namespace std { template <typename I, typename F> F for_each(I _i, I _e, F _f) { for (; _i != _e; ++_i) _f(*_i); return _f; } }
template <typename T> struct TCHold { T m_f; TCHold(DMibKeepsArgument T const &_f) : m_f(_f) {} ~TCHold() {} };
struct CA { CD mp_Root;
void m1() { auto l1 = [&](CD *q) mutable { TCHold H([&] { (void)(*q).f_Get(); }); (void)H; }; l1(&mp_Root); } // C the actor's member
void m2() { auto l1 = [&]() mutable -> auto & { return mp_Root; }; auto &r = l1(); TCHold H([&] { (void)r.f_Get(); }); (void)H; } // C by a result
void m3() { auto l1 = [&, pThis = this]() mutable { TCHold H([&] { (void)pThis->mp_Root.f_Get(); }); (void)H; }; l1(); } }; // C
void c11() { CD Root; auto l1 = [&, &c = Root]() mutable { TCHold H([&] { (void)c.f_Get(); }); (void)H; }; l1(); } // C
void c12() { CD Root; auto l1 = [&, c = &Root]() mutable { TCHold H([&] { (void)(*c).f_Get(); }); (void)H; }; l1(); } // C
void c13() { CD Root; auto l1 = [&](CD *q) mutable { TCHold H([&] { (void)(*q).f_Get(); }); (void)H; }; l1(&Root); } // C
void c14() { CD Root; auto l1 = [&](CD &q) mutable { TCHold H([&] { (void)q.f_Get(); }); (void)H; }; l1(Root); } // C
void c15() { CD Root; auto k1 = [&](auto &&_g) -> decltype(auto) { return _g(Root); }; k1([&](auto &&q) mutable { TCHold H([&] { (void)q.f_Get(); }); (void)H; }); } // C
void c16(CD &_Root) { auto l1 = [&](CD *q) mutable { TCHold H([&] { (void)(*q).f_Get(); }); (void)H; }; l1(&_Root); } // C
void c17(CD &_Root) { auto l1 = [&]() mutable -> CD & { return _Root; }; auto &r = l1(); TCHold H([&] { (void)r.f_Get(); }); (void)H; } // C
void c18() { CD Root; auto l1 = [&, c = Root](auto &&) mutable { TCHold H([&] { (void)c.f_Get(); }); (void)H; }; l1(1); } // C generic
void c19() { CD Root; int a1[2] = {}; std::for_each(a1, a1 + 2, [&, c = Root](auto &&) mutable { TCHold H([&] { (void)c.f_Get(); }); (void)H; }); } // C
void w11() { auto l1 = [&](CD &q) { static TCHold H([&] { (void)q.f_Get(); }); (void)H; }; CD Root; l1(Root); } // W a static
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'Root' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an ob{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: 'Root' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures {{.*}}
void c20() { CD L; auto f = [&, &c = L] { CV H; H.f_Insert([&] { (void)c.f_Get(); }); }; f(); } // W known false until 7.2.1g, a holder of a closure's own, by trust in its undeclared destructor (the pushed head misses it, as it does where the destructor gives it out): by reference
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
