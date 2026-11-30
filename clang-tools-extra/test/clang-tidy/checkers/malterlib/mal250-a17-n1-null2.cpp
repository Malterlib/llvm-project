// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// N1: lvalue conditionals with the unannotated arm first.
#include "malterlib-actor-phase.h"
// Mechanism 4, part c: characterising the conditional-operator hole.
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
DMibStaticStorage int const *fg_Get();
DMibStaticStorage int const *g_p = nullptr;
int const *fg_Plain();
void d1(int const *_pF) { fg_Need(g_p ? &gc_X : _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void d2(int const *_pF) { fg_Need(!g_p ? _pF : &gc_X); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void d4() { int Local = 0; fg_Need(g_p ? g_p : &Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void d5(int const *_pF) { int const *q = _pF; fg_Need(g_p ? g_p : q); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void d6(int const *_pF) { fg_Need(_pF ? _pF : g_p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void d8(int const *_pF) { int const *p = g_p; fg_Need(p ? p : _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void d9() { fg_Need(g_p ? g_p : fg_Plain()); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void d10(int const *_pF) { fg_Need(g_p ? _pF : &gc_X); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void d11(int const *_pF, bool _b) { fg_Need(_b ? &gc_X : _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void d12(int const *_pF) { fg_Need(g_p ? nullptr : _pF); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void d13(int const *_pF) { int const *r = _pF; if (g_p) r = &gc_X; fg_Need(r); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
