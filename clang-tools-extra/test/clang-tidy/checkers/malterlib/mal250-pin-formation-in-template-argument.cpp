// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A changeable view of an annotated slot formed in a template argument of a template that only a system header uses is reported
// where user code names it (g2 M1).
#include "malterlib-actor-phase.h"
#include "mal250-pin-system-value.h"
struct CD { int m_V = 0; };
inline constexpr CD gc_D;
DMibStaticStorage inline CD const *g_pS = nullptr;
inline CD const *g_pPlain = nullptr;
struct CHolder { DMibStaticStorage CD const *m_p = nullptr; CD const *m_pPlain = nullptr; };
void f_3(CHolder &_Holder) { CD Local; _Holder.*fg_SystemValue<&CHolder::m_p>() = &Local; } // W [0.4.5] a pointer to the member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:65: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken here, through which what ma{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:83: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:65: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken here, through which what ma{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:83: warning: 'Local' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here ({{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-5]]:83: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what {{.*}}
void f_11() { *fg_SystemValue<&g_pPlain>() = &gc_D; } // C [0.4.5] not annotated
void f_12(CHolder &_Holder) { _Holder.*fg_SystemValue<&CHolder::m_pPlain>() = &gc_D; } // C [0.4.5]
