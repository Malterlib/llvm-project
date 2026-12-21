// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// An exception caught by value is a local of its handler; the exception object a reference is caught to ends with its last
// handler: a view of it kept beyond is reported (R56, B10).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; int m_a[2] = {}; };
inline CD const *g_p = nullptr;
inline int const *g_pInt = nullptr;
void fg_May();
int fg_Use(CD const *_p);
void f_21() { try { fg_May(); } catch (CD const &_E) { g_p = &_E; } } // W [7.5.9]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
void f_22() { try { fg_May(); } catch (CD _E) { g_p = &_E; } } // W [7.5.9] by value
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
void f_23() { CD const *p = nullptr; try { fg_May(); } catch (CD const &_E) { p = &_E; } if (p) fg_Use(p); } // W [7.5.9] kept in a local beyond the handler
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
void f_24() { try { fg_May(); } catch (CD &_E) { g_pInt = &_E.m_a[1]; } } // W [7.5.9] a part of it
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
CD const *f_25() { try { fg_May(); } catch (CD const &_E) { return &_E; } return nullptr; } // W [7.5.9] returned
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
