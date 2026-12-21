// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A changeable view of an annotated slot that is loaded or made const in the same expression is used up where it is formed,
// through a conditional too, each arm by itself (N13).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
inline constexpr CD gc_D;
DMibStaticStorage inline CD const *g_pA = nullptr;
DMibStaticStorage inline CD const *g_pB = nullptr;
void fg_Need(DMibStaticStorage CD const *_p);
void fg_Look(CD const *const &_rp);
void fg_Change(CD const *&_rp);
void f_3(bool _b) { (void)**(_b ? &g_pA : &g_pB); } // C [6.1.8] loaded
void f_4(bool _b) { *(_b ? &g_pA : &g_pB) = &gc_D; } // C [6.1.8] the destination of a store of what is static
void f_6(bool _b) { fg_Need(*(_b ? &g_pA : &g_pB)); } // C [6.1.2] the value loaded is static
void f_11(bool _b) { CD const *&r = *(_b ? &g_pA : &g_pB); (void)r; } // W [6.1.8] a changeable reference
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:37: warning: 'g_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to ca{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:37: warning: 'g_pB' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to ca{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:37: warning: 'g_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to ca{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:37: warning: 'g_pB' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to ca{{.*}}
void f_12(bool _b) { fg_Change(*(_b ? &g_pA : &g_pB)); } // W [6.1.8]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:32: warning: 'g_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to ca{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:32: warning: 'g_pB' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to ca{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:32: warning: 'g_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to ca{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:32: warning: 'g_pB' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to ca{{.*}}
void f_13(bool _b) { CD Local; *(_b ? &g_pA : &g_pB) = &Local; } // W [6.1.4]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:56: warning: 'g_pA' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:56: warning: 'g_pB' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:56: warning: 'Local' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here ({{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:56: warning: 'g_pA' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-5]]:56: warning: 'g_pB' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what{{.*}}
