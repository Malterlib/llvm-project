// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DEFAULT %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 39 (CONTRACTS.md §2.3 "Usability on real actors", P3): DMibRunsGivenFunctionInPlace verified in the
// annotated body by the new engine (`// W` reported, `// C` clean), and its misuses (by both). Since Assignment 42 (fix
// list 13) the verification is a default: the run without an engine option reports the same.
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using NMib::fg_Move;
using NMib::fg_Forward;
struct CRun { int operator () (int) const; };
template <typename F> DMibKeepsGivenFunction TCFuture<int> fg_Keeps(F _f);
template <typename F> int fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f);
template <typename F> int fg_InPlaceByValue(DMibRunsGivenFunctionInPlace F _f);
template <typename F> int fg_Other(F &&_f);
template <typename F> void fg_Store(F &&_f) { (void)_f; }
inline CRun g_Kept;
inline CRun *g_pKept;
struct CRunner : CActor { TCFuture<int> f_Run(DMibRunsGivenFunctionInPlace CRun _f) { co_return _f(1); } };
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: '_f' is declared to be called by 'f_Run' only before it returns (DMibRunsGivenFunctionInPl{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:81: warning: '_f' is declared to be called by 'f_Run' only before it returns (DMibRunsGivenFunctionInPl{{.*}}
// A declaration whose body isn't seen is no coroutine here (reported where its body is); with a future result it isn't
// credited (mayBeCoroutine).
struct CRunnerDeclared : CActor { TCFuture<int> f_Run(DMibRunsGivenFunctionInPlace CRun _f); }; // W its result has a promise: by its declaration it may be a coroutine, a body here or not (R355 (c))
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_f' is declared DMibRunsGivenFunctionInPlace, but what 'f_Run' returns is a type with a promise, so by its declaration it may be a coroutine{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:89: warning: '_f' is declared DMibRunsGivenFunctionInPlace, but what 'f_Run' returns is a type with a promise, so by its declaration it may be a coroutine{{.*}}

// The verification: every way the callable can be used in the body.
int fg_Called(DMibRunsGivenFunctionInPlace CRun const &_f) { return _f(1) + _f(2); } // C called, twice
int fg_CalledInLoop(DMibRunsGivenFunctionInPlace CRun const &_f, int _n) { int Sum = 0; for (int i = 0; i < _n; ++i) Sum += _f(i); return Sum; } // C in a loop
int fg_Moved(DMibRunsGivenFunctionInPlace CRun _f) { return fg_Move(_f)(1); } // C called through a move
int fg_GivenOn(DMibRunsGivenFunctionInPlace CRun const &_f) { return fg_InPlace(_f); } // C given to a parameter declared so
int fg_GivenOnForwarded(DMibRunsGivenFunctionInPlace CRun &&_f) { return fg_InPlace(fg_Forward<CRun>(_f)); } // C forwarded to one
int fg_GivenOnCopied(DMibRunsGivenFunctionInPlace CRun const &_f) { return fg_InPlaceByValue(_f); } // C copied into one by value
int fg_InPlaceLambda(DMibRunsGivenFunctionInPlace CRun const &_f) { return [&] { return _f(3); }(); } // C a lambda called in place by reference
int fg_InPlaceLambdaCopy(DMibRunsGivenFunctionInPlace CRun _f) { return [_f] { return _f(3); }(); } // C a lambda called in place by copy
int fg_Function(DMibRunsGivenFunctionInPlace int (*_f)(int)) { return _f(1); } // C a pointer to a function called
int fg_Stored(DMibRunsGivenFunctionInPlace CRun const &_f) { g_Kept = _f; return 0; } // W stored
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'fg_Stored' is declared to call the callable it is given only before it returns (DMibRunsG{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:71: warning: 'fg_Stored' is declared to call the callable it is given only before it returns (DMibRunsG{{.*}}
CRun fg_Returned(DMibRunsGivenFunctionInPlace CRun _f) { return _f; } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'fg_Returned' is declared to call the callable it is given only before it returns (DMibRun{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:65: warning: 'fg_Returned' is declared to call the callable it is given only before it returns (DMibRun{{.*}}
int fg_Address(DMibRunsGivenFunctionInPlace CRun &_f) { g_pKept = &_f; return 0; } // W its address kept
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'fg_Address' is declared to call the callable it is given only before it returns (DMibRuns{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:67: warning: 'fg_Address' is declared to call the callable it is given only before it returns (DMibRuns{{.*}}
int fg_Local(DMibRunsGivenFunctionInPlace CRun const &_f) { CRun Copy = _f; return Copy(1); } // W a copy kept in a local
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'fg_Local' is declared to call the callable it is given only before it returns (DMibRunsGi{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:73: warning: 'fg_Local' is declared to call the callable it is given only before it returns (DMibRunsGi{{.*}}
int fg_Leaving(DMibRunsGivenFunctionInPlace CRun const &_f) { fg_Store([&] { return _f(1); }); return 0; } // W captured by a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'fg_Leaving' is declared to call the callable it is given only before it returns (DMibRuns{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:73: warning: 'fg_Leaving' is declared to call the callable it is given only before it returns (DMibRuns{{.*}}
int fg_LeavingCopy(DMibRunsGivenFunctionInPlace CRun _f) { fg_Store([_f] { return _f(1); }); return 0; } // W captured by copy by a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'fg_LeavingCopy' is declared to call the callable it is given only before it returns (DMib{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:70: warning: 'fg_LeavingCopy' is declared to call the callable it is given only before it returns (DMib{{.*}}
int fg_LaterLambda(DMibRunsGivenFunctionInPlace CRun const &_f) { auto l = [&] { return _f(1); }; return l(); } // C [oracle batch, item 1: a local closure that is only called is in place, the one notion; W before]
int fg_GivenElsewhere(DMibRunsGivenFunctionInPlace CRun const &_f) { return fg_Other(_f); } // W given to a parameter not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'fg_GivenElsewhere' is declared to call the callable it is given only before it returns (D{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:86: warning: 'fg_GivenElsewhere' is declared to call the callable it is given only before it returns (D{{.*}}
int fg_Kept(DMibRunsGivenFunctionInPlace CRun _f) { (void)fg_Keeps(_f); return 0; } // W given to what keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'fg_Kept' is declared to call the callable it is given only before it returns (DMibRunsGiv{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:68: warning: 'fg_Kept' is declared to call the callable it is given only before it returns (DMibRunsGiv{{.*}}
int fg_Dispatched(TCActor<CRunner> _Actor, DMibRunsGivenFunctionInPlace CRun _f) { (void)_Actor(&CRunner::f_Run, fg_Move(_f)); return 0; } // W an actor call runs it later
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'fg_Dispatched' is declared to call the callable it is given only before it returns (DMibR{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:114: warning: 'fg_Dispatched' is declared to call the callable it is given only before it returns (DMibR{{.*}}
int fg_Reference(DMibRunsGivenFunctionInPlace CRun const &_f) { CRun const &r = _f; return r(1); } // W a reference bound to it
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'fg_Reference' is declared to call the callable it is given only before it returns (DMibRu{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:81: warning: 'fg_Reference' is declared to call the callable it is given only before it returns (DMibRu{{.*}}
int fg_InitCapture(DMibRunsGivenFunctionInPlace CRun _f) { return [g = _f] { return g(1); }(); } // C copied into an init capture of a lambda called in place (Assignment 40 fix list 8, B-3: decided)
int fg_OtherParameterUntouched(int _x, DMibRunsGivenFunctionInPlace CRun const &_f) { return _x + _f(_x); } // C

// The misuses.
TCFuture<int> fg_Coroutine(DMibRunsGivenFunctionInPlace CRun _f) { co_return _f(1); } // W a coroutine
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_f' is declared to be called by 'fg_Coroutine' only before it returns (DMibRunsGivenFunct{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:62: warning: '_f' is declared to be called by 'fg_Coroutine' only before it returns (DMibRunsGivenFunct{{.*}}
DMibKeepsGivenFunction int fg_Both(DMibRunsGivenFunctionInPlace CRun _f) { return _f(1); } // W together with DMibKeepsGivenFunction
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_f' is declared to be called by 'fg_Both' only before it returns (DMibRunsGivenFunctionIn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: 'fg_Both' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' {{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-3]]:70: warning: '_f' is declared to be called by 'fg_Both' only before it returns (DMibRunsGivenFunctionIn{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-4]]:83: warning: 'fg_Both' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' {{.*}}
DMibRunsGivenFunction int fg_BothRuns(DMibRunsGivenFunctionInPlace CRun _f, int _i) { return _f(_i); } // W together with DMibRunsGivenFunction
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_f' is declared to be called by 'fg_BothRuns' only before it returns (DMibRunsGivenFuncti{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:73: warning: '_f' is declared to be called by 'fg_BothRuns' only before it returns (DMibRunsGivenFuncti{{.*}}
int fg_Later(CRun _f);
int fg_Later(DMibRunsGivenFunctionInPlace CRun _f) { return _f(1); } // W not on the first declaration
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_f' is declared to be called by 'fg_Later' only before it returns (DMibRunsGivenFunctionI{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:48: warning: '_f' is declared to be called by 'fg_Later' only before it returns (DMibRunsGivenFunctionI{{.*}}
inline auto g_Lambda = [](DMibRunsGivenFunctionInPlace CRun _f) { return _f(1); }; // W a lambda's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: a lambda or one of its parameters is declared to call the callable it is given only before{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:24: warning: a lambda or one of its parameters is declared to call the callable it is given only before{{.*}}
struct CBase { virtual int f_Visit(DMibRunsGivenFunctionInPlace CRun const &_f) = 0; };
struct CDerived : CBase { int f_Visit(CRun const &_f) override { return _f(1); } }; // W an override that differs
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_f' of 'f_Visit' isn't declared to be called only before it returns (DMibRunsGivenFunctio{{.*}}
// CHECK-MESSAGES-DEFAULT: :[[@LINE-2]]:31: warning: '_f' of 'f_Visit' isn't declared to be called only before it returns (DMibRunsGivenFunctio{{.*}}
