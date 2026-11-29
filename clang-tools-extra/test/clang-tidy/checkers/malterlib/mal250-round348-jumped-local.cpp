// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-uninitialized -Wno-sometimes-uninitialized
// RUN: %check_clang_tidy -check-suffix=CAPTURE -std=c++23-or-later %s malterlib-coroutine-reference-capture %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-uninitialized -Wno-sometimes-uninitialized

// Round 348, static-storage finding 1: an empty set of reaching values
// proves nothing, in every prover; a local declared without an initializer
// is indeterminate from the start of the function, so a path that jumps past
// its declaration (a `switch` case, a `goto` into its block) brings that
// value, for the lists and the credit alike (lines marked // W must warn,
// // C must stay clean).
#include "malterlib-actor-phase.h"
int const g_Value = 0;
TCFuture<int> fg_Wait();
void fg_Take(DMibStaticStorage int const *_p);
struct CHolder { DMibStaticStorage int const *m_p = nullptr; };

// (a) No value reaches: none proves nothing.
void fg_SwitchEmpty(int x) { switch (x) { int const *p; case 1: fg_Take(p); } } // W (not reported by 5714b1ede0bb)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:73: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
void fg_GotoEmpty() { goto L; { int const *p; L: fg_Take(p); } } // W (not reported by 5714b1ede0bb)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:58: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
void fg_Member(CHolder &h) { goto L; { int const *p; L: h.m_p = p; } } // W (not reported by 5714b1ede0bb)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:65: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but wh{{.*}}

// (b) A path that jumps past the declaration brings its indeterminate value.
void fg_SwitchSkip(int x) { switch (x) { int const *p; case 0: p = &g_Value; [[fallthrough]]; case 1: fg_Take(p); } } // W (not reported by 5714b1ede0bb)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:111: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
void fg_GotoSkip(bool b) { if (b) goto L; { int const *p; p = &g_Value; L: fg_Take(p); } } // W (not reported by 5714b1ede0bb)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
void fg_GotoControl(bool b) { { int const *p; if (b) goto L; p = &g_Value; L: fg_Take(p); } } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
void fg_Assigned(int x) { switch (x) { case 0: { int const *p; p = &g_Value; fg_Take(p); } } } // C every path passes the declaration and the assignment

// The credit side alike: a reference captured to what it points to.
auto fg_SkipOne(bool b) { if (b) goto L; { int const *p; p = &g_Value; L: return [&r = *p]() -> TCFuture<int> { co_await fg_Wait(); co_return r; }; } } // W (not reported by 5714b1ede0bb)
// CHECK-MESSAGES-CAPTURE: :[[@LINE-1]]:84: warning: a TCFuture coroutine lambda captures 'r' by reference but is not called directly where 'r'{{.*}}
auto fg_SkipCapture() { goto L; { int const *p; L: return [&r = *p]() -> TCFuture<int> { co_await fg_Wait(); co_return r; }; } } // W
// CHECK-MESSAGES-CAPTURE: :[[@LINE-1]]:61: warning: a TCFuture coroutine lambda captures 'r' by reference but is not called directly where 'r'{{.*}}
auto fg_Static() { int const *p = &g_Value; return [&r = *p]() -> TCFuture<int> { co_await fg_Wait(); co_return r; }; } // C
