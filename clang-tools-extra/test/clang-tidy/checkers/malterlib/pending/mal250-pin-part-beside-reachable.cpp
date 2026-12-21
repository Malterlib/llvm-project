// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// A function with a part source and a reachable source: each return is answered by one of them, and what is only reached from the
// part source is answered by neither.
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value = 0; CPlain *m_pNext = nullptr; };
struct CBox { CPlain m_Plain; CPlain m_Array[4]; CPlain *m_pRaw = nullptr; CPlain &m_Ref; };
CPlain *f_1(DMibReturnsReachable() CPlain &_a, DMibReturnsPart() CBox &_b) { return _b.m_pRaw; } // W [6.5.3] what the part source's raw pointer points to
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'f_1'{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}'f_1'{{.*}}
CPlain *f_2(DMibReturnsReachable() CPlain &_a, DMibReturnsPart() CBox &_b) { return _b.m_Plain.m_pNext; } // W [6.5.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'f_2'{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}'f_2'{{.*}}
CPlain *f_5(DMibReturnsReachable() CPlain &_a, DMibReturnsPart() CBox &_b) { CPlain *p = _b.m_pRaw; return p; } // W [6.5.3] through a local
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'f_5'{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}'f_5'{{.*}}
