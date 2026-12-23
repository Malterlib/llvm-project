// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A helper that sets a pointer by a reference parameter and is not lowered where it runs, as another closure calls it: the change is not told, the report of the reading closure stays (R268).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
struct CObj { int f_Get() const; int m_n; }; extern bool g_b; inline CObj *g_p; inline CObj *g_q; void fg_May(); extern int g_n; using FF = NMib::NFunction::TCFunction<void ()>; inline FF g_f; template <typename F> void fg_Un(F const &_f) { }
void a01() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } } // W one, alone
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } } // W two
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:250: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a03() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; g_f = [k] { CObj *z; k(z, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } } // W two, the helper called by a copy that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:289: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; g_f = [&k] { CObj *z; k(z, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } } // W two, the helper called in a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'k' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:192: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:290: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; fg_Un([&k] { CObj *z; k(z, nullptr); }); { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } } // W two, in one given undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'k' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:193: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:291: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; FF f = [&k] { CObj *z; k(z, nullptr); }; f(); { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } } // W two, in a function object
// CHECK-MESSAGES: :[[@LINE-1]]:198: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:296: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; auto m = [&k] { CObj *z; k(z, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } } // W two, in one that never runs
// CHECK-MESSAGES: :[[@LINE-1]]:195: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:293: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } g_f = [&k] { CObj *z; k(z, nullptr); }; } // W two, one that leaves after
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:250: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:265: warning: 'k' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a09() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; fg_Un(k); { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } { CObj S; CObj *p = nullptr; auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } } // W two, the helper itself given
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:260: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b01() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, &S); return p; }; g_q = l(); } } // W by reference, one
// CHECK-MESSAGES: :[[@LINE-1]]:134: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b04() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; g_f = [&k] { CObj *z; k(z, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, &S); return p; }; g_q = l(); } { CObj S; CObj *p = nullptr; auto l = [&] { k(p, &S); return p; }; g_q = l(); } } // W by reference, a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'k' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:174: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:174: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:254: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-5]]:254: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void b05() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; g_f = [&k] { CObj *z; k(z, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, &S); return p; }; g_q = l(); } } // W by reference, one, a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'k' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:174: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:174: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void c01() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; { CObj S; CObj *p = nullptr; k(p, &S); g_q = p; } } // W straight
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c04() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; g_f = [&k] { CObj *z; k(z, nullptr); }; { CObj S; CObj *p = nullptr; k(p, &S); g_q = p; } { CObj S; CObj *p = nullptr; k(p, &S); g_q = p; } } // W straight, two, a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'k' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:146: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:196: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c05() { auto k = [](CObj *&_r, CObj *_s) { _r = _s; }; fg_Un(k); { CObj S; CObj *p = nullptr; k(p, &S); g_q = p; } } // W straight, the helper given
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void d01() { auto k = [&](CObj *_s) { return _s; }; { CObj S; auto l = [&] { return k(&S); }; g_q = l(); } } // W by a result
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void d04() { auto k = [&](CObj *_s) { return _s; }; g_f = [&k] { k(nullptr); }; { CObj S; auto l = [&] { return k(&S); }; g_q = l(); } } // W by a result, a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'k' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:129: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void d05() { auto k = [&](CObj *_s) { return _s; }; g_f = [&k] { k(nullptr); }; { CObj S; g_q = k(&S); } } // W by a result, straight
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'k' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:97: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e01() { auto k = [&](CObj *_s) { g_q = _s; }; { CObj S; k(&S); } } // W stored in it
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e04() { auto k = [&](CObj *_s) { g_q = _s; }; g_f = [&k] { k(nullptr); }; { CObj S; k(&S); } } // W stored in it, a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'k' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void e05() { auto k = [&](CObj *_s) { g_q = _s; }; g_f = [&k] { k(nullptr); }; { CObj S; auto l = [&] { k(&S); }; l(); } } // W stored in it, through one
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'k' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
