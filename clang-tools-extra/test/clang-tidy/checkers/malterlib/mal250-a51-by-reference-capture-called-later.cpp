// RUN: %check_clang_tidy -std=c++20-or-later -check-suffixes=DEF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++20-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 51 item 2 (Assignment 50 item 1, decided: reading R1). A local holding what has static storage duration,
// captured BY REFERENCE by a lambda that is called LATER (not where it is written), and only read there: reported by
// both engines. This is the stated price of CONTRACTS.md §2.5.0: "A closure that isn't spliced leaves with everything it
// captures by reference, where it is made ... Only a lambda called in place (spliced) is followed. This is the old
// engine's behaviour, false positive on a callback that only reads included; it can be revisited only together with a
// rule that verifies what callees keep." In the closure's own root the capture is `Captured(c)`, contents unknown at
// entry: the closure may run after `c` changed or ended, which that root can't see. A credit for a by-reference capture
// (reading R2) is not built. The same lambdas called in place are followed (C).
// FP: correct code, reported: the stated price. C: correct code, clean.
#include "malterlib-actor-phase.h"
typedef char const *TV;
inline constexpr char gc_C = 0;
void fg_Need(DMibStaticStorage TV _p);
bool fg_B();

void fPlain() { TV c = &gc_C; auto l = [&c] { fg_Need(c); }; l(); } // FP: the plain form
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void fDefault() { TV c = &gc_C; auto l = [&] { fg_Need(c); }; l(); } // FP: a default by-reference capture
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:56: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void fCopied() { TV c = &gc_C; auto l = [&c] { TV d = c; fg_Need(d); }; l(); } // FP: through a local of the closure
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:66: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void fInPlace() { TV c = &gc_C; [&c] { fg_Need(c); }(); } // C: called in place, followed
void fInPlaceConditional() { TV c = &gc_C; [&c] { fg_Need(fg_B() ? c : c); }(); } // C
