// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A closure's parameter ends with its call (7.5.2). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using FF = TCFunction<void ()>; struct CP { FF m_f; }; struct CD2 { int m_V; };
inline int g_n; struct CV { FF m_f; };
void a01() { FF q; auto f = [&](int _n) { q = [&] { ++_n; }; }; f(1); q(); } // C|W a closure's parameter ends with its call
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing '_{{.*}}
void a02() { CP q; auto f = [&](int _n) { q.m_f = [&] { ++_n; }; }; f(1); q.m_f(); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:52: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void a03() { CP q; [&](CD2 _d) { q.m_f = [&] { ++_d.m_V; }; }(CD2()); q.m_f(); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:43: warning: '_d' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after{{.*}}
void a04(int _n) { CP q; q.m_f = [&] { ++_n; }; q.m_f(); } // C|W the function's own ends after every local (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:35: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void a05() { auto f = [&](int _n) { CP q; q.m_f = [&] { ++_n; }; q.m_f(); }; f(1); } // C|W a local of the same closure (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:52: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void a06() { auto f = [&](int _n) { auto g = [&] { CP q; q.m_f = [&] { ++_n; }; q.m_f(); }; g(); }; f(1); } // C|C one of a closure within it
// A pointer that is stepped, in a class that keeps an argument, and lists in lists: linear.
struct CNo { CNo *m_pLeft, *m_pRight, *m_pUp, *m_pNext, *m_pPrev, *m_pChild; int m_n; };
struct CWalk { FF m_f; CNo *m_pRoot; void f_Set(DMibKeepsArgument FF const &_f) { m_f = _f; } void f_Walk(int k) { CNo *p = m_pRoot; while (p) { p->m_n = 1; switch (k) { case 1: p = p->m_pLeft; break; case 2: p = p->m_pRight; break; case 3: p = p->m_pUp; break; case 4: p = p->m_pNext; break; case 5: p = p->m_pPrev; break; case 6: p = p->m_pChild; break; } } } }; // C
struct B0 { FF m; }; struct B1 { B0 m; }; struct B2 { B1 m; }; struct B3 { B2 m; }; struct B4 { B3 m; }; struct B5 { B4 m; }; struct B6 { B5 m; }; struct B7 { B6 m; }; struct B8 { B7 m; }; struct B9 { B8 m; }; struct B10 { B9 m; }; struct B11 { B10 m; }; struct B12 { B11 m; }; struct B13 { B12 m; }; struct B14 { B13 m; }; struct B15 { B14 m; }; struct B16 { B15 m; }; struct B17 { B16 m; }; struct B18 { B17 m; }; struct B19 { B18 m; }; struct B20 { B19 m; }; struct B21 { B20 m; }; struct B22 { B21 m; }; struct B23 { B22 m; }; struct B24 { B23 m; }; struct B25 { B24 m; }; struct B26 { B25 m; }; struct B27 { B26 m; }; struct B28 { B27 m; }; struct B29 { B28 m; }; struct B30 { B29 m; }; inline B30 g_B;
struct CBraces { FF m_f; void f_Set(DMibKeepsArgument FF const &_f) { m_f = _f; } void f_Out() { g_B = B30{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{m_f}}}}}}}}}}}}}}}}}}}}}}}}}}}}}}}; } }; // C|W kept in a global, inside thirty lists
// CHECK-MESSAGES-ON: :[[@LINE-1]]:104: warning: 'm_f' can refer to what 'CBraces' is given to keep only as long as the object lives (DMibKeepsArgument), but h{{.*}}
