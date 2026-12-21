// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// A changeable view of an annotated slot formed in a template argument of a template that only a system header uses is reported
// where user code names it (g2 M1).
#include "malterlib-actor-phase.h"
#include "mal250-pin-system-value.h"
struct CD { int m_V = 0; };
inline constexpr CD gc_D;
DMibStaticStorage inline CD const *g_pS = nullptr;
inline CD const *g_pPlain = nullptr;
struct CHolder { DMibStaticStorage CD const *m_p = nullptr; CD const *m_pPlain = nullptr; };
void f_1() { *fg_SystemValue<&g_pS>() = g_pPlain; } // W [0.4.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}DMibStaticStorage{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}DMibStaticStorage{{.*}}
void f_2() { CD const **pp = fg_SystemValue<&g_pS>(); (void)pp; } // W [0.4.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}DMibStaticStorage{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}DMibStaticStorage{{.*}}
