// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugExclusions: list}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --check-prefix=ACC --implicit-check-not=exclusion-unaccounted

// Fix list 19 item 1: a root whose solve is skipped (SOLVER.md §9k) can give nothing; a lambda that captured by
// reference a capture of the closure it is written in (`k` below) names that capture as its root's place, and a store
// into it writes a capture credit the outer closure's solve reads: such a root is solved (the debug mode solves every
// root and fails the accounting on a skipped one that gave something). Marks: // W wrong, // C correct code.
// ACC: exclusion-accounting definitions {{[0-9]+}} unaccounted 0
#include "malterlib-actor-phase.h"
typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
void fg_Need(DMibStaticStorage TV _p);
void f_Local()
{
	char L = 0;
	TV vt0 = nullptr;
	fg_Need([vt0, x = &L]() mutable { auto k = [&] { vt0 = x; }; k(); return vt0; }()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
}
void f_Static()
{
	TV vt0 = nullptr;
	fg_Need([vt0, x = &gc_C]() mutable { auto k = [&] { vt0 = x; }; k(); return vt0; }()); // C (reported by both engines: a call's result proves nothing)
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
}
void f_Annotated()
{
	TV vt0 = nullptr;
	fg_Need([vt0, x = g_p]() mutable { auto k = [&] { vt0 = x; }; k(); return vt0; }()); // C (reported by both engines: a call's result proves nothing)
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
}
