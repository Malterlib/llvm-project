// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A pointer changed in a closure that is not lowered where it runs, one statement a line: told by nothing in the lowered body around it (R268).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CObj { int f_Get() const; int m_n; }; extern bool g_b; extern int g_n; inline CObj *g_p; inline CObj *g_q;
#define P CObj S; CObj *p = nullptr;
#define K auto k = [](CObj *&_r, CObj *_s) { _r = _s; };
#define M auto m = [&k] { CObj *z; k(z, nullptr); };
#define L auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l();
#define R auto l = [&] { k(p, &S); return p; }; g_q = l();
void a1() { K M
{ P L } // W 1
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
{ P L } // W 2
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
{ P L } // W 3
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
}
void a2() { K M
{ P R } // W 1
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
{ P R } // W 2
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
{ P R } // W 3
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
}
void a3() { K
{ P L } // W 1
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
{ P L } // W 2
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
M }
void a4() { K M
{ P L } // W alone
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
}
void a5() { K
{ P auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; auto m = [&] { l(); }; g_q = l(); } // W not lowered
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
{ P L } // W 2
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
{ P L } // W 3
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
}
void a6() { K
{ P L } // W 1
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
{ P auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; auto m = [&] { l(); }; g_q = l(); } // W not lowered
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
{ P L } // W 3
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
}
#define KA auto k = [](CObj *&_r, DMibReturnsPart() CObj *_s) -> CObj * { _r = _s; return _s; };
#define KR auto k = [](auto &self, CObj *&_r, CObj *_s) -> void { if (g_b) self(self, _r, _s); _r = _s; };
#define KN auto k = [&](DMibReturnsPart() CObj *_s) -> CObj * { p = _s; return _s; };
void t01() { KA { P auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; g_q = l(); } } // W annotated, copy
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void t02() { KA { P auto l = [&] { k(p, &S); return p; }; g_q = l(); } } // W annotated
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void t03() { KA { P k(p, &S); g_q = p; } } // W annotated, straight
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void t04() { KR { P auto l = [&] { k(k, p, &S); return p; }; g_q = l(); } } // W recursive
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void t05() { KR { P auto l = [p, &S, &k]() mutable { k(k, p, &S); return p; }; g_q = l(); } } // W recursive, copy
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void t06() { { P KN auto l = [&] { k(&S); return p; }; g_q = l(); } } // W by its name
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void t07() { { P KN auto l = [&] { k(&S); g_q = p; }; l(); } } // W kept in it
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void t08() { KA { P auto l = [&] { k(p, &S); }; l(); g_q = p; } } // W read after
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void t09() { KA { P auto l = [&] { k(p, &S); return p; }; auto n = [&] { return l(); }; g_q = n(); } } // W two deep
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void t10() { KA { P auto l = [&] { k(p, &S); auto *q = p; return q; }; g_q = l(); } } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void t11() { KA { P auto l = [&]() -> CObj *& { k(p, &S); return p; }; g_q = l(); } } // W a reference
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void t12() { KA { P auto l = [&] { return p; }; k(p, &S); g_q = l(); } } // W changed outside before
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void t13() { KA { P auto l = [&] { return p; }; g_q = l(); k(p, &S); } } // C changed after
void t14() { KA { P auto l = [&] { auto *q = p; k(p, &S); return q; }; g_q = l(); } } // known false: C read before
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void u01() { K { P auto l = [p, &S, &k]() mutable { k(p, &S); return p; }; auto m = [&] { l(); }; g_q = l(); } } // W l not lowered, k neither
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u02() { K { P auto l = [&] { k(p, &S); return p; }; auto m = [&] { l(); }; g_q = l(); } } // W the same by reference
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u03() { { P auto l = [&] { p = &S; return p; }; auto m = [&] { l(); }; g_q = l(); } } // W l not lowered, its own change
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u04() { { P auto l = [p, &S]() mutable { p = &S; return p; }; auto m = [&] { l(); }; g_q = l(); } } // W the same in its copy
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u05() { { P auto k = [&] { p = &S; }; auto l = [&] { k(); return p; }; auto m = [&] { l(); }; g_q = l(); } } // W by the name
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u06() { { P auto l = [&] { return &S; }; auto m = [&] { l(); }; g_q = l(); } } // W the address
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u07() { { P p = &S; auto l = [&] { return p; }; auto m = [&] { l(); }; g_q = l(); } } // W changed before
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u08() { K { P auto l = [&] { k(p, &S); }; auto m = [&] { l(); }; l(); g_q = p; } } // W changed in l
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u09() { { P auto l = [&] { p = &S; }; auto m = [&] { l(); }; l(); g_q = p; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u10() { K { P auto l = [&] { k(p, &S); g_q = p; }; auto m = [&] { l(); }; l(); } } // W kept in l
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u11() { K { P auto l = [&]() -> CObj *& { k(p, &S); return p; }; auto m = [&] { l(); }; g_q = l(); } } // W by reference
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u12() { K { P auto l = [&] { k(p, &S); return p; }; auto m = [&] { l(); }; CObj *q = l(); g_q = q; } } // W through a local
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u13() { K { P auto l = [&] { k(p, &S); return p; }; auto m = [&] { l(); }; auto n = [&] { return l(); }; g_q = n(); } } // W through another
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u14() { K { CObj *q = nullptr; { P auto l = [&] { k(p, &S); return p; }; auto m = [&] { l(); }; q = l(); } q->f_Get(); } } // W a local around
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'S' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'S'{{.*}}
struct CH { CObj *m_p; }; inline CH g_H; void u15() { K { P auto l = [&] { k(p, &S); return CH{p}; }; auto m = [&] { l(); }; g_H = l(); } } // W in an object
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:132: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// Past the budget: a helper of 400 statements called 13 times in each of four closures. Some closures are taken out, and the helper with them.
#define S1 g_n = g_n + 1;
#define S10 S1 S1 S1 S1 S1 S1 S1 S1 S1 S1
#define S100 S10 S10 S10 S10 S10 S10 S10 S10 S10 S10
#define C1 k(p, &S);
#define C13 C1 C1 C1 C1 C1 C1 C1 C1 C1 C1 C1 C1 C1
#define LB auto l = [p, &S, &k]() mutable { C13 return p; }; g_q = l();
void b1() { auto k = [](CObj *&_r, CObj *_s) { S100 S100 S100 S100 _r = _s; };
{ P LB } // W 1
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
{ P LB } // W 2
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
{ P LB } // W 3
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
{ P LB } // W 4
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
}
