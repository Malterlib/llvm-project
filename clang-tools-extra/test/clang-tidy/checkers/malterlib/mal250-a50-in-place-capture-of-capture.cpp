// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 50 item 2 (SOLVER.md §9i, continued): a closure written at an argument bound to a parameter declared
// DMibRunsGivenFunctionInPlace runs before that call returns, so each of its by-reference captures is a use in place of
// what it captures, whatever the captured variable is: the parameter itself, the parameter of a lambda called in place
// bound to it, a copy of it in a lambda called in place, an init capture by reference of it. The making consumes the
// capture and records it (CCaptureCredits::InPlaceCallableOf); the closure's root follows the capture as the
// parameter, so what the closure does with it is judged there. W: wrong code (reported); C: correct code.
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
struct CRun { int operator () (int) const; };
CRun const *g_pRun;
template <typename F> int fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f) { return 0 * static_cast<int>(sizeof(_f)); }
template <typename F> void fg_Store(F &&_f) { (void)_f; }

// The parameter of a static lambda called in place, bound to the parameter.
int fA1(DMibRunsGivenFunctionInPlace CRun const &_f) { [](CRun const &g) static { (void)fg_InPlace([&](int i) { return g(i); }); }(_f); return 0; } // C
int fA2(DMibRunsGivenFunctionInPlace CRun const &_f) { [](CRun const &g) static { (void)fg_InPlace([&](int i) { g_pRun = &g; return i; }); }(_f); return 0; } // W: kept by the closure
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: 'fA2' is declared to call the callable it is given only befo{{.*}}
int fA3(DMibRunsGivenFunctionInPlace CRun const &_f) { [](CRun const &g) static { (void)fg_InPlace([&](int i) { fg_Store(g); return i; }); }(_f); return 0; } // W: given on to a callee not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: 'fA3' is declared to call the callable it is given only befo{{.*}}
int fA4(DMibRunsGivenFunctionInPlace CRun const &_f) { [](CRun const &g) static { auto k = [&](int i) { return g(i); }; (void)fg_InPlace(k); }(_f); return 0; } // W: the closure is held in a local first
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'fA4' is declared to call the callable it is given only befo{{.*}}
int fA5(DMibRunsGivenFunctionInPlace CRun const &_f) { [](auto &g) static { (void)fg_InPlace([&](int i) { g_pRun = &g; return i; }); }(_f); return 0; } // W: a generic lambda's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'fA5' is declared to call the callable it is given only befo{{.*}}

// A copy of the parameter in a lambda called in place (kept in place, B-3), captured by reference.
int fB1(DMibRunsGivenFunctionInPlace CRun const &_f) { [g = _f] { (void)fg_InPlace([&](int i) { g_pRun = &g; return i; }); }(); return 0; } // W: kept by the closure
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'fB1' is declared to call the callable it is given only befo{{.*}}
int fB2(DMibRunsGivenFunctionInPlace CRun const &_f) { [_f] { (void)fg_InPlace([&](int i) { return _f(i); }); }(); return 0; } // C
int fB3(DMibRunsGivenFunctionInPlace CRun const &_f) { [_f] { (void)fg_InPlace([&](int i) { g_pRun = &_f; return i; }); }(); return 0; } // W: kept by the closure (silent before: the capture refers to the copy, which the closure's root didn't follow)
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'fB3' is declared to call the callable it is given only befo{{.*}}

// An init capture by reference of the parameter.
int fC1(DMibRunsGivenFunctionInPlace CRun const &_f) { (void)fg_InPlace([&r = _f](int i) { return r(i); }); return 0; } // C
int fC2(DMibRunsGivenFunctionInPlace CRun const &_f) { (void)fg_InPlace([&r = _f](int i) { g_pRun = &r; return i; }); return 0; } // W: kept by the closure
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'fC2' is declared to call the callable it is given only befo{{.*}}

// A closure given in place inside a closure given in place: the record is made by the outer closure's root.
int fD1(DMibRunsGivenFunctionInPlace CRun const &_f) { [](CRun const &g) static { (void)fg_InPlace([&](int i) { return fg_InPlace([&](int j) { return g(i + j); }); }); }(_f); return 0; } // C
int fD2(DMibRunsGivenFunctionInPlace CRun const &_f) { [](CRun const &g) static { (void)fg_InPlace([&](int i) { return fg_InPlace([&](int j) { g_pRun = &g; return i + j; }); }); }(_f); return 0; } // W: kept by the innermost closure
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: 'fD2' is declared to call the callable it is given only befo{{.*}}
int fD3(DMibRunsGivenFunctionInPlace CRun const &_f) { [](CRun const &g) static { (void)fg_InPlace([&](int i) { fg_Store([&] { return g(i); }); return i; }); }(_f); return 0; } // W: the inner closure leaves
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: 'fD3' is declared to call the callable it is given only befo{{.*}}
