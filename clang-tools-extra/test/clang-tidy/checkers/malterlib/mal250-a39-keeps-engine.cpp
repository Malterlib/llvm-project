// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DEFAULT %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=RULES %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.NewEngineRules: 'DMibKeepsGivenFunction'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=BOTH %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: both}}" -- -I %S/Inputs
// RUN: clang-tidy --checks='-*,malterlib-coroutine-lambda-call' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: new, malterlib-coroutine-lambda-call.DebugExclusions: engine}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --check-prefix=SHORTCUT

// Assignment 39 (CONTRACTS.md §2.6): the engine of DMibKeepsGivenFunction is chosen per rule on
// malterlib-coroutine-lambda-call: by default the old engine (NewEngineRules doesn't name it), the new engine when
// NewEngineRules names it or Engine is `new`, both with their differences under `both`. The shortcut runs the new
// engine when the translation unit defines a function whose body it verifies. A function it can't analyse gets the
// "not analysed" warning, which NOLINT suppresses.
// SHORTCUT: exclusion-engine ran

#include "malterlib-concurrency.h"
using NMib::fg_Move;
struct CRun { TCFuture<int> operator () () const; };
template <typename F> DMibKeepsGivenFunction TCFuture<int> fg_Keeps(F _f);
template <typename F> TCFuture<int> fg_Drops(F _f);
template <typename F> unsigned long fg_Leak(F _f);

// K-D1: an explicit-cast copy, which only the old engine reports.
DMibKeepsGivenFunction TCFuture<int> fg_CastCopy(CRun _f) { return fg_Keeps(CRun(_f)); } // C (the old engine reports it)
// CHECK-MESSAGES-DEFAULT: :[[@LINE-1]]:77: warning: 'fg_CastCopy' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:77: warning: 'fg_CastCopy' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:77: warning: engine difference (DMibKeepsGivenFunction): the old engine reports '_f' here (unproven), t{{.*}}

// Reported by both.
DMibKeepsGivenFunction TCFuture<int> fg_Dropped(CRun _f) { return fg_Drops(_f); } // W
// CHECK-MESSAGES-DEFAULT: :[[@LINE-1]]:76: warning: 'fg_Dropped' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}
// CHECK-MESSAGES-RULES: :[[@LINE-2]]:76: warning: 'fg_Dropped' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:76: warning: 'fg_Dropped' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:76: warning: 'fg_Dropped' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}

// Of a coroutine, taken by reference: at the parameter, by both.
DMibKeepsGivenFunction TCFuture<int> fg_ByReference(CRun const &_f) { co_return co_await _f(); } // W
// CHECK-MESSAGES-DEFAULT: :[[@LINE-1]]:65: warning: 'fg_ByReference' is declared to keep the callable it is given (DMibKeepsGivenFunction), bu{{.*}}
// CHECK-MESSAGES-RULES: :[[@LINE-2]]:65: warning: 'fg_ByReference' is declared to keep the callable it is given (DMibKeepsGivenFunction), bu{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:65: warning: 'fg_ByReference' is declared to keep the callable it is given (DMibKeepsGivenFunction), bu{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:65: warning: 'fg_ByReference' is declared to keep the callable it is given (DMibKeepsGivenFunction), bu{{.*}}

// Not analysed by the new engine (a variably modified type), and its warning suppressed by NOLINT.
DMibKeepsGivenFunction unsigned long fg_Refused(CRun _f, int _n)
{
	char Buffer[_n];
// CHECK-MESSAGES-RULES: :[[@LINE-1]]:2: warning: 'fg_Refused' is not analysed by the malterlib checks because it uses a variably modified t{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:2: warning: 'fg_Refused' is not analysed by the malterlib checks because it uses a variably modified t{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:2: warning: engine difference (DMibKeepsGivenFunction): the new engine reports 'fg_Refused' here (not {{.*}}
	return sizeof((fg_Leak(_f), Buffer)); // W (the new engine: not analysed, warned above)
// CHECK-MESSAGES-DEFAULT: :[[@LINE-1]]:25: warning: 'fg_Refused' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:25: warning: 'fg_Refused' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:25: warning: engine difference (DMibKeepsGivenFunction): the old engine reports '_f' here (unproven), t{{.*}}
}
DMibKeepsGivenFunction unsigned long fg_RefusedNolint(CRun _f, int _n)
{
	char Buffer[_n]; // NOLINT(malterlib-coroutine-lambda-call)
	return sizeof((fg_Leak(_f), Buffer)); // NOLINT(malterlib-coroutine-lambda-call)
}
