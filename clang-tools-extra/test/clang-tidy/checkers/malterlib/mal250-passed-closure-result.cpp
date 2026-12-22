// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// What a closure that is passed in gives is kept in a local that outlives what it was given. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
inline int *g_p; void fg_Use(int *_p); struct CFr { int *operator () (int *_p) const { return _p; } };
template <typename F> void t01(F &&_f) { int *p = nullptr; { int L = 0; p = _f(&L); } fg_Use(p); } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
template <typename F> void t02(F &&_f) { int *p = nullptr; { int L = 0; p = _f(&L); fg_Use(p); } } // C|W not read after (known: right C)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
template <typename F> void t03(F &&_f) { int L = 0; g_p = _f(&L); } // C|W into a global
// CHECK-MESSAGES-ON: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
template <typename F> int *t04(F &&_f) { int L = 0; return _f(&L); } // C|W returned
// CHECK-MESSAGES-ON: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
template <typename F> void t05(F _f) { int *p = nullptr; { int L = 0; p = _f(&L); } fg_Use(p); } // C|W by value
// CHECK-MESSAGES-ON: :[[@LINE-1]]:75: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
template <typename F> void t06(F &&_f) { int *p = nullptr; { int L = 0; int *q = _f(&L); p = q; } fg_Use(p); } // C|W by a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:94: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void t07() { int *p = nullptr; auto f = [](int *_p) { return _p; }; { int L = 0; p = f(&L); } fg_Use(p); } // C|W its own closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:86: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void u() { t01([](int *_p) { return _p; }); t02([](int *_p) { return _p; }); t03([](int *_p) { return _p; }); t04([](int *_p) { return _p; }); t05([](int *_p) { return _p; }); t06([](int *_p) { return _p; }); }
template <typename F> void v01(F &&_f) { int *p = nullptr; { int L = 0; p = _f(&L); } fg_Use(p); } // C|W a functor
// CHECK-MESSAGES-ON: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void v() { v01(CFr()); }
