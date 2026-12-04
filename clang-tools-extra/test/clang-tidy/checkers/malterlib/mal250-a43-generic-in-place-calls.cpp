// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: old}}" -- -I %S/Inputs

// Assignment 43 item 6 (LOWERING.md "Side branch: generic lambdas in place"): DMibKeepsGivenFunction and
// DMibRunsGivenFunctionInPlace (which has no old engine) through a generic lambda called where it is written, lowered
// in place as a lambda that isn't generic is. `// W` reported, `// C` clean; `// LIMIT` a form that stays a closure
// that leaves (an explicit object parameter, a generic lambda held in a local and called twice), reported as before.
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using NMib::fg_Move;
template <class T> concept CAny = true;
template <typename F> void fg_Store(F &&_f) { (void)_f; }

// DMibKeepsGivenFunction.
struct CRunK { TCFuture<int> operator () () const; };
template <typename F> DMibKeepsGivenFunction TCFuture<int> fg_Keeps(F _f);
template <typename F> TCFuture<int> fg_Drops(F _f);
DMibKeepsGivenFunction TCFuture<int> k01(CRunK _f) { [&](auto) { (void)fg_Keeps(_f); }(0); return {}; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:55: warning: 'k01' is declared to keep the callable it is given (DMibKeep{{.*}}
DMibKeepsGivenFunction TCFuture<int> k02(CRunK _f) { [&](auto) { (void)fg_Drops(_f); }(0); return {}; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:81: warning: 'k02' is declared to keep the callable it is given (DMibKeep{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'k02' is declared to keep the callable it is given (DMibKeep{{.*}}
DMibKeepsGivenFunction TCFuture<int> k03(CRunK _f) { [=](auto) { (void)fg_Keeps(_f); }(0); return {}; } // C by copy
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:55: warning: 'k03' is declared to keep the callable it is given (DMibKeep{{.*}}
DMibKeepsGivenFunction TCFuture<int> k04(CRunK _f) { [&]<class T>(T) { (void)fg_Keeps(_f); }(0); return {}; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:55: warning: 'k04' is declared to keep the callable it is given (DMibKeep{{.*}}
DMibKeepsGivenFunction TCFuture<int> k05(CRunK _f) { [&] { [&](auto) { (void)fg_Keeps(_f); }(0); }(); return {}; } // C nested
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:61: warning: 'k05' is declared to keep the callable it is given (DMibKeep{{.*}}
DMibKeepsGivenFunction TCFuture<int> k06(CRunK _f) { [&](auto) { (void)_f; }(0); co_await _f(); co_return 0; } // C awaited after
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:55: warning: 'k06' is declared to keep the callable it is given (DMibKeep{{.*}}
DMibKeepsGivenFunction TCFuture<int> k07(CRunK _f) { [&](auto) { fg_Store(_f); }(0); co_await _f(); co_return 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:75: warning: 'k07' is declared to keep the callable it is given (DMibKeep{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'k07' is declared to keep the callable it is given (DMibKeep{{.*}}
DMibKeepsGivenFunction TCFuture<int> k08(CRunK _f) { [&](this auto const &) { (void)fg_Keeps(_f); }(); return {}; } // LIMIT
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:55: warning: 'k08' is declared to keep the callable it is given (DMibKeep{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'k08' is declared to keep the callable it is given (DMibKeep{{.*}}

// DMibRunsGivenFunctionInPlace (no old engine).
struct CRun { int operator () (int) const; };
template <typename F> int fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f);
int r01(DMibRunsGivenFunctionInPlace CRun const &_f) { [&](auto) { (void)_f(1); }(0); return 0; } // C
int r02(DMibRunsGivenFunctionInPlace CRun const &_f) { [&](auto) { fg_Store(_f); }(0); return 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:77: warning: 'r02' is declared to call the callable it is given only befo{{.*}}
int r03(DMibRunsGivenFunctionInPlace CRun const &_f) { [_f](auto) { (void)_f(1); }(0); return 0; } // C by copy
int r04(DMibRunsGivenFunctionInPlace CRun const &_f) { [&](auto... a) { (void)_f(1); }(0, 1); return 0; } // C a pack
int r05(DMibRunsGivenFunctionInPlace CRun const &_f) { [&](CAny auto) { (void)_f(1); }(0); return 0; } // C constrained
int r06(DMibRunsGivenFunctionInPlace CRun const &_f) { [&]<class T>() { (void)_f(1); }.template operator()<int>(); return 0; } // C
int r07(DMibRunsGivenFunctionInPlace CRun const &_f) { [&](auto) { [&](auto) { (void)fg_InPlace(_f); }(0); }(0); return 0; } // C
int r08(DMibRunsGivenFunctionInPlace CRun const &_f) { [&r = _f](auto) { (void)r(1); }(0); return 0; } // C an init capture
int r09(DMibRunsGivenFunctionInPlace CRun const &_f) { return [&](auto) -> CRun const & { return _f; }(0)(1); } // W returned: not the callable as it is (the definition)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:91: warning: 'r09' is declared to call the callable it is given only befo{{.*}}
int r10(DMibRunsGivenFunctionInPlace CRun const &_f) { fg_Store([&](auto) -> CRun const & { return _f; }(0)); return 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:93: warning: 'r10' is declared to call the callable it is given only befo{{.*}}
template <typename F> int r11(DMibRunsGivenFunctionInPlace F &&_f) { [&](auto) { (void)_f(1); }(0); return 0; } // C a template
inline int r11i(CRun &_r) { return r11(_r); }
int r12(DMibRunsGivenFunctionInPlace CRun const &_f) { [&](this auto const &) { (void)_f(1); }(); return 0; } // LIMIT
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'r12' is declared to call the callable it is given only befo{{.*}}
int r13(DMibRunsGivenFunctionInPlace CRun const &_f) { auto l = [&](auto) { (void)_f(1); }; l(0); l(0.5); return 0; } // LIMIT
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: 'r13' is declared to call the callable it is given only befo{{.*}}
