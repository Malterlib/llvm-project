// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U4): what an annotated declaration or an
// annotated call gives may be null; no way is pruned on it.
#include "malterlib-actor-phase.h"
int g_X;
int const *fg_Plain();
DMibStaticStorage int const *fg_Get();
void fg_Need(DMibStaticStorage int const *_p);
void f1(int const *_pF) { DMibStaticStorage int const *p = fg_Plain(); if (p) return; fg_Need(_pF); }
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f2(int const *_pF) { DMibStaticStorage int const *p = &g_X; if (p) return; fg_Need(_pF); }
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f3(int const *_pF, DMibStaticStorage int const *_pA) { DMibStaticStorage int const *p = _pA; if (p) return; fg_Need(_pF); }
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f4(int const *_pF, DMibStaticStorage int const *_pA) { if (_pA) return; fg_Need(_pF); }
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f5(int const *_pF) { int const *p = fg_Get(); if (p) return; fg_Need(_pF); }
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f6(int const *_pF) { if (fg_Get() != nullptr) return; fg_Need(_pF); }
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f7(int const *_pF) { int const *p = fg_Get(); while (p) {} fg_Need(_pF); }
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
struct C { DMibStaticStorage int const *f_Get() const; void f(int const *_pF) { if (!f_Get()) fg_Need(_pF); } };
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f9(int const *_pF, DMibStaticStorage int const *_pA) { int const *p = _pA; if (p) return; fg_Need(_pF); }
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
