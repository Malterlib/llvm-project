// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// What holds a view of a local and is declared in a scope that encloses the local's is reported unless it is given another
// value on every way before the local ends (R55, C28).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
struct CView { CD const *m_p = nullptr; };
bool fg_B();
void fg_Use(CD const *_p);
void f_11() { CD const *p = nullptr; { CD L; p = &L; if (fg_B()) p = nullptr; } fg_Use(p); } // W [7.5.2] on one way only
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' e{{.*}}
void f_13() { CD const *p = nullptr; for (int i = 0; i < 2; ++i) { CD L; p = &L; if (i) continue; p = nullptr; } fg_Use(p); } // W [7.5.2] left by a continue
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' e{{.*}}
