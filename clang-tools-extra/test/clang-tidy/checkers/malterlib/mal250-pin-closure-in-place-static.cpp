// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// One notion of a closure in place for the value rules, here DMibStaticStorage: a local read by reference in it stays tracked
// (R32), one assigned in it has the new value (R40), a reference to a local is another name of it (R28), a parameter is what
// each call gives, the result what is returned to that call, an init capture what it is made from (R39), and a closure kept in
// an init capture of one in place is in place (R41). A closure that leaves proves nothing.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
struct CD { int m_V = 0; };
inline constexpr CD gc_D;
inline constexpr CD gc_E;
void fg_Need(DMibStaticStorage CD const *_p);
void fg_Look(CD const *_p);
template <typename tf_F> void fg_InPlace(DMibRunsGivenFunctionInPlace tf_F &&_f) { _f(); }
template <typename tf_F> void fg_Later(tf_F _f) { (void)_f; }
void f_1() { CD const *p = &gc_D; [&] { fg_Look(p); }(); fg_Need(p); } // C [2.1.5] read by reference, called where written
void f_4() { CD const *p = nullptr; [&] { p = &gc_D; }(); fg_Need(p); } // C [2.1.5] assigned in the body
void f_6() { CD const *p = &gc_D; [](CD const *_p) { fg_Need(_p); }(p); } // C [3.3.3] a parameter is what the call gives
void f_10() { [p = &gc_D] { fg_Need(p); }(); } // C [3.3.2] an init capture
void f_12() { CD const *p = &gc_D; CD const *const &r = p; fg_Need(r); fg_Need(p); } // C [2.2.1] a reference to const
void f_13() { CD const *p = nullptr; CD const *&r = p; r = &gc_D; fg_Need(p); } // C [2.2.1] a write through the reference
struct CTarget : CActor { int f_Run(DMibStaticStorage CD const *_p); };
void f_17() { CD const *p = &gc_D; [p] [[clang::annotate("other")]] () { fg_Need(p); }(); } // C [3.1.2] an annotated closure
void f_19(bool _b) { CD const *p = nullptr; if (_b) p = &gc_D; fg_Need(p); } // C [2.1.2] null or static on each way
void f_21() { CD const *p = &gc_D; CD Local; [&] { p = &Local; }(); fg_Need(p); } // W [2.1.5] assigned something else in the body
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:77: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:77: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void f_22(bool _b) { CD Local; CD const *p = &Local; [&] { if (_b) p = &gc_D; }(); fg_Need(p); } // W [2.1.5] on one way only
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:92: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:92: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void f_23() { CD Local; auto f = [](CD const *_p) { fg_Need(_p); }; f(&gc_D); f(&Local); } // W [3.3.3] judged by the strictest call
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void f_24() { CD Local; auto f = [&] { return &Local; }; fg_Need(f()); } // W [3.3.4]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:66: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void f_25(bool _b) { CD Local; auto f = [&]() -> CD const * { if (_b) return &gc_D; return &Local; }; fg_Need(f()); } // W [3.3.4] one of the returns
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:111: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:111: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void f_26() { CD Local; [p = &Local] { fg_Need(p); }(); } // W [3.3.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:48: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void f_27() { CD Local; CD const *p = &gc_D; CD const *&r = p; r = &Local; fg_Need(p); } // W [2.2.1]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void f_28() { CD const *p = &gc_D; fg_Later([&] { p = nullptr; }); fg_Need(p); } // W [2.1.5] captured by reference by a closure that leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:76: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:46: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:76: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void f_29() { CD const *p = &gc_D; fg_Later([p] { fg_Need(p); }); } // W [3.4.2] a value isn't inferred in a closure that leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:59: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:59: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
