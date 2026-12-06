// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DEF %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: old}}" -- -I %S/Inputs

// Assignment 49 item 2 (the full remote tier of af5e8807bc90, F5). A lambda with a static call operator called in place
// inside the initializer of a static local, given the callable and only copying it: the initializer calls nothing that
// isn't constexpr, so clang constant-evaluates it (it is accepted with `constinit`); it never runs and nothing is
// copied: correct code (fix list 8, A-2's kind, as the same initializer without the static lambda). The old engine
// reports it; the default engine is silent. The same initializer with a call that isn't constexpr runs, and lets the
// callable go: reported by both.
// Second part: a closure written at an argument of a DMibRunsGivenFunctionInPlace parameter, capturing by reference a
// name that holds the callable other than the parameter itself (the parameter of a static lambda called in place, an
// init capture of a lambda called in place): correct code that is reported, the stated limit "a capture of a capture"
// of SOLVER.md §9i (continued); the same closure capturing the parameter itself is credited.
// W: wrong code; C: correct code; FP: correct code the default reports.
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
void fg_Nop();
struct CRun { int operator () (int) const; };
template <typename F> void fg_Store(F &&_f) { (void)_f; }
template <typename F> int fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f) { return 0 * static_cast<int>(sizeof(_f)); }

DMibKeepsGivenFunction void fK1(CRun _f);
void fK1(CRun _f) { static int Once = [&] { [](auto &g) static { CRun l = g; (void)l; }(_f); return 0; }(); (void)Once; } // C: constant
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:89: warning: 'fK1' is declared to keep the callable it is given (DMibKeep{{.*}}
DMibKeepsGivenFunction void fK2(CRun _f);
void fK2(CRun _f) { static int Once = [&] { [](CRun &g) static { CRun l = g; (void)l; }(_f); return 0; }(); (void)Once; } // C: constant
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:89: warning: 'fK2' is declared to keep the callable it is given (DMibKeep{{.*}}
DMibKeepsGivenFunction void fK3(CRun _f);
void fK3(CRun _f) { static int Once = [&] { [](auto &g) static { CRun l = g; (void)l; }(_f); fg_Nop(); return 0; }(); (void)Once; } // W: it runs
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:75: warning: 'fK3' is declared to keep the callable it is given (DMibKeep{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:89: warning: 'fK3' is declared to keep the callable it is given (DMibKeep{{.*}}
DMibKeepsGivenFunction void fK4(CRun _f);
void fK4(CRun _f) { static int Once = [&] { [](CRun &g) static { CRun l = g; (void)l; fg_Nop(); }(_f); return 0; }(); (void)Once; } // W: it runs
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:75: warning: 'fK4' is declared to keep the callable it is given (DMibKeep{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:99: warning: 'fK4' is declared to keep the callable it is given (DMibKeep{{.*}}
DMibKeepsGivenFunction void fK5(CRun _f);
void fK5(CRun _f) { static int Once = [&] { [](auto &g) static { fg_Store(g); }(_f); return 0; }(); (void)Once; } // W: it runs
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:75: warning: 'fK5' is declared to keep the callable it is given (DMibKeep{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:81: warning: 'fK5' is declared to keep the callable it is given (DMibKeep{{.*}}

int fI1(DMibRunsGivenFunctionInPlace CRun const &_f) { [](CRun const &g) static { (void)fg_InPlace([&](int i) { return g(i); }); }(_f); return 0; } // FP: the stated limit
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:101: warning: 'fI1' is declared to call the callable it is given only befo{{.*}}
int fI2(DMibRunsGivenFunctionInPlace CRun const &_f) { [](auto &g) static { (void)fg_InPlace([&](int i) { return g(i); }); }(_f); return 0; } // FP: the stated limit
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:95: warning: 'fI2' is declared to call the callable it is given only befo{{.*}}
int fI3(DMibRunsGivenFunctionInPlace CRun const &_f) { [g = _f] { (void)fg_InPlace([&](int i) { return g(i); }); }(); return 0; } // FP: the stated limit
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:85: warning: 'fI3' is declared to call the callable it is given only befo{{.*}}
int fI4(DMibRunsGivenFunctionInPlace CRun const &_f) { [&] { (void)fg_InPlace([&](int i) { return _f(i); }); }(); return 0; } // C: the parameter itself
int fI5(DMibRunsGivenFunctionInPlace CRun const &_f) { [](CRun const &g) static { g(1); }(_f); return 0; } // C: called
int fI6(DMibRunsGivenFunctionInPlace CRun const &_f) { [](CRun const &g) static { fg_Store([&] { return g(1); }); }(_f); return 0; } // W: a closure that leaves
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:93: warning: 'fI6' is declared to call the callable it is given only befo{{.*}}
