// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A holder copied into locals: each of them is asked as a holder of its own (7.6.4). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
#ifndef DMibSharedPart
#define DMibSharedPart [[clang::annotate("malterlib-shared-part")]]
#define DMibEntryView [[clang::annotate("malterlib-entry-view")]]
#endif

struct CD { int m_V = 0; }; using FFn = TCFunction<void ()>; extern bool g_b;
struct CVec { FFn m_f; CVec(); CVec(CVec const &); CVec &operator = (CVec const &); ~CVec(); template <typename F> void f_Insert(DMibKeepsArgument F &&_f) {} };
inline CVec g_P; inline FFn g_f;
#define S CD L; CVec A; CVec &r0 = A; CVec &r1 = g_b ? r0 : r0; CVec D; D.f_Insert([&] { (void)L; }); r1 = D;
void a01() { S } // C (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { S g_P = A; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a03() { S g_P = r1; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { S g_P = r0; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { S g_f = r1.m_f; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { S CVec E; E = A; g_P = E; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { S CVec E; E = r1; } // C (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { S CVec E; CVec F; E = A; F = E; g_P = F; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a09() { S CVec E; CVec F; E = A; F = E; } // C (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a10() { CVec Z; { S Z = A; } } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a11() { CVec Z; { S CVec E; E = A; Z = E; } } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a12() { S auto l = [&] { g_P = A; }; l(); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a13() { S auto l = [&](CVec &_x) { _x = A; }; l(g_P); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a14() { S CVec E; auto l = [&](CVec &_x) { _x = A; }; l(E); g_P = E; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a15() { S static CVec s; s = A; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a16() { S CVec E; E = A; A = E; } // C (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a17() { S CVec E; E = A; A = E; g_P = E; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
CVec a18() { S CVec E; E = A; return E; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a19() { S CVec E[2]; E[0] = A; g_P = E[1]; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a20() { S CVec *p = new CVec; *p = A; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a21() { CD L; CVec A; CVec B; CVec &r = g_b ? A : B; CVec D; D.f_Insert([&] { (void)L; }); r = D; g_P = B; } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:79: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
