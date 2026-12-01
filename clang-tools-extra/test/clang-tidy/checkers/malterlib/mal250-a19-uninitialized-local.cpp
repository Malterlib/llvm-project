// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 19 item 4 (CONTRACTS.md §2.5.0, after the sixth audit): a local declared without an initializer is proven
// by all its stores like any other (`int const *p; if (…) p = a; else p = b;`); a read before any store, on some way,
// is no proof. The sixth audit's k1e.cpp and the read-before-store shapes the old engine reports.
#include "malterlib-actor-phase.h"
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
void fg_Need(DMibStaticStorage int const *_p);
int fg_NeedI(DMibStaticStorage int const *_p);
bool fg_B();
void e01() { int const *p; p = &gc_X; fg_Need(p); } // C
void e02() { int const *p; p = &gc_X; int x = fg_NeedI(p); (void)x; } // C
void e03() { int const *p; int x = (p = &gc_X, 0) ? fg_NeedI(p) : 0; (void)x; } // C
void e04() { int const *p; (p = &gc_X, 0) ? fg_NeedI(p) : 0; } // C
void e05() { int const *p; p = &gc_X; (void)(true ? fg_NeedI(p) : 0); } // C
void e06() { int const *p; p = g_p; fg_Need(p); } // C
void e07() { int const *p; p = nullptr; fg_Need(p); } // C
void e08() { int const *p; if (true) p = &gc_X; fg_Need(p); } // C
void e09() { int const *p; { p = &gc_X; } fg_Need(p); } // C
void e10() { int const *p; p = &gc_X; fg_Need(p); fg_Need(p); } // C
void e11() { int const *p; p = &gc_X; int const *q = p; fg_Need(q); } // C
void e12(bool _b) { int const *p; if (_b) p = &gc_X; else p = g_p; fg_Need(p); } // C both branches (real6 C3)
void e13() { int const *p; int const *q; p = &gc_X; q = p; fg_Need(q); } // C through another default-initialized local
void w1() { int const *p; fg_Need(p); p = &gc_X; } // B read before any store
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w2(bool _b) { int const *p; if (_b) p = &gc_X; fg_Need(p); } // B no store on one way
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w3() { int const *p; for (int i = 0; i < 3; ++i) { if (i) fg_Need(p); p = &gc_X; } } // B read on a way before the store
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w4() { int const *p; int const *q = p; p = &gc_X; fg_Need(q); } // B copied before any store
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w5() { int const *p; while (fg_B()) { fg_Need(p); p = &gc_X; } } // B in a loop, before the store
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w6() { int const *p; int const *q; q = p; p = &gc_X; fg_Need(q); } // B copied before any store, assigned
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w7() { int L = 0; int const *p; p = &gc_X; if (fg_B()) p = &L; fg_Need(p); } // B a second store unproven
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w8(int const *_pF) { if (fg_B()) _pF = &gc_X; fg_Need(_pF); } // B a parameter has the caller's value
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w9(int const *_pF) { _pF = _pF; fg_Need(_pF); } // B a parameter assigned itself
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void fg_Throw();
void w10() { try { fg_Throw(); } catch (int const *x) { if (fg_B()) x = &gc_X; fg_Need(x); } } // B a catch parameter has the exception's value
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
