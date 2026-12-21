// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// What holds a view of a local and is declared in a scope that encloses the local's is reported unless it is given another
// value on every way before the local ends (R55, C28).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
struct CView { CD const *m_p = nullptr; };
bool fg_B();
void fg_Use(CD const *_p);
void f_1() { CD const *p = nullptr; { CD L; p = &L; fg_Use(p); p = nullptr; } fg_Use(p); } // C [7.5.2]
void f_2() { CD const *p = nullptr; for (int i = 0; i < 2; ++i) { CD L; p = &L; fg_Use(p); p = nullptr; } } // C [7.5.2] in a loop
void f_3() { static CD s_D; CD const *p = nullptr; { CD L; p = &L; if (fg_B()) p = nullptr; else p = &s_D; } fg_Use(p); } // C [7.5.2] on each way
void f_14() { CD const *p = nullptr; { CD L; p = &L; p = nullptr; p = &L; } fg_Use(p); } // W [7.5.2] set again
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'L'{{.*}}
void f_15() { CD const *p = nullptr; { CD L; CD M; p = &L; p = &M; } fg_Use(p); } // W [7.5.2] the other value is a view of what ends too
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'M'{{.*}}
