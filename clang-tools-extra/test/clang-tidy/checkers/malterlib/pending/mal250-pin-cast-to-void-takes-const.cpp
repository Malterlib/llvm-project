// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// A C-style or functional cast of a pointer to const to `void *` or to a base loses the const at the first level, as the
// const_cast spelling does (g2 M3).
#include "malterlib-cast-away-const.h"
struct CBase { int m_n = 0; };
struct CD : CBase { int m_V = 0; };
using CVoidPointer = void *;
using CBasePointer = CBase *;
void fg_Take(void *_p);
void f_1(CD const *_p) { fg_Take((void *)_p); } // W [9.2.1]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}_p{{.*}}
void f_2(CD const *_p) { fg_Take(CVoidPointer(_p)); } // W [9.2.1] a functional cast
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}_p{{.*}}
void f_3(CD const *_p) { CBase *q = (CBase *)_p; q->m_n = 1; } // W [9.2.1] to a base
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}_p{{.*}}
void f_4(CD const *_p) { CBase *q = CBasePointer(_p); q->m_n = 1; } // W [9.2.1]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}_p{{.*}}
void f_5(CD const &_r) { fg_Take((void *)&_r); } // W [9.2.1]
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}_r{{.*}}
void f_6(CD const &_r) { ((CBase &)_r).m_n = 1; } // W [9.2.1] a reference
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}_r{{.*}}
