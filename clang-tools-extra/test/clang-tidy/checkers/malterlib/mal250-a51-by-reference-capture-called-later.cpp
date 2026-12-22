// RUN: %check_clang_tidy -std=c++20-or-later -check-suffixes=DEF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DEFINITION-2 2.1.5, 3.2 (R32): a local holding what has static storage duration, captured BY REFERENCE by a lambda kept
// in a local that is only called, LATER than where it is written, and only read there, is proven by every store into it,
// as one read by a lambda called where it is written. C: correct code, clean; FP: correct code, reported.
#include "malterlib-actor-phase.h"
typedef char const *TV;
inline constexpr char gc_C = 0;
void fg_Need(DMibStaticStorage TV _p);
bool fg_B();

void fPlain() { TV c = &gc_C; auto l = [&c] { fg_Need(c); }; l(); } // C: the plain form
void fDefault() { TV c = &gc_C; auto l = [&] { fg_Need(c); }; l(); } // C: a default by-reference capture
void fCopied() { TV c = &gc_C; auto l = [&c] { TV d = c; fg_Need(d); }; l(); } // C: through a local of the closure
void fInPlace() { TV c = &gc_C; [&c] { fg_Need(c); }(); } // C: called in place, followed
void fInPlaceConditional() { TV c = &gc_C; [&c] { fg_Need(fg_B() ? c : c); }(); } // C
void fChangedAfter(TV _p) { TV c = &gc_C; auto l = [&] { fg_Need(c); }; c = _p; l(); } // W: the maker stores another value
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
