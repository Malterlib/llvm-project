// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 19 item 5 (CONTRACTS.md §2.5.0, after the sixth audit): a by-copy capture of a closure that is its own root
// is proven by all its stores: the one where the closure is made (proven when what it copies is, in the enclosing
// root) and, of a mutable lambda, those in its own root, when nothing else there names the copy.
#include "malterlib-actor-phase.h"
typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
void fg_Need(DMibStaticStorage TV _p);
bool fg_B();
void fg_Take(TV *);
void c1() { TV p = &gc_C; auto l = [p] { fg_Need(p); }; l(); } // C
void c2() { auto l = [p = g_p] { fg_Need(p); }; l(); } // C
void c3() { TV p = &gc_C; auto l = [p] { return [p] { fg_Need(p); }; }; l()(); } // W (Assignment 91 item 4: the inner closure leaves, returned: p must be declared DMibStaticStorage)
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void c4() { TV p = &gc_C; auto l = [p]() mutable { if (fg_B()) p = g_p; fg_Need(p); }; l(); } // C
void w1(TV _pF) { auto l = [_pF] { fg_Need(_pF); }; l(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w2() { char L = 0; TV p = &gc_C; auto l = [p, &L]() mutable { p = &L; fg_Need(p); }; l(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w3() { char L = 0; TV p = &gc_C; auto l = [p, &L]() mutable { if (fg_B()) p = &L; fg_Need(p); }; l(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w4() { TV p = &gc_C; auto l = [p]() mutable { fg_Take(&p); fg_Need(p); }; l(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w5() { char L = 0; TV p = &gc_C; p = &L; auto l = [p] { fg_Need(p); }; l(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w6(TV _pF) { TV p = &gc_C; auto l = [p, _pF] { return [p = _pF] { fg_Need(p); }; }; l()(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
