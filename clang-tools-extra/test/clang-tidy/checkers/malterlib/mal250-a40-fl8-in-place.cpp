// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: new}}" -- -I %S/Inputs

// Assignment 40, fix list 8 (reviews/audit-keeps-1) and item 1 (CONTRACTS.md §2.3 "Usability on real actors", P3):
// DMibRunsGivenFunctionInPlace verified by the new engine. B-1: "a coroutine" is decided by the body where the
// definition is seen (§5.8); B-3 (decided): every capture of the callable by a lambda called in place keeps it in
// place, the same captures by a lambda not called in place are reported; B-2: a stated limit; and the verification side
// of the credit: a by-reference capture of the callable by a closure written at an argument bound to a parameter
// declared so is judged in the closure's own body. `// W` reported, `// C` clean.
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using NMib::fg_Move;
struct CRun { int operator () (int) const; };
template <typename F> int fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f) { return 0 * sizeof(_f); }
template <typename F> int fg_InPlaceByValue(DMibRunsGivenFunctionInPlace F _f) { return 0 * sizeof(_f); }
template <typename F> int fg_Other(F &&_f) { return 0 * sizeof(_f); }
template <typename F> void fg_Store(F &&_f) { (void)_f; }
template <typename F> F &&fg_KeepClosure(F &&_f) { return static_cast<F &&>(_f); }
inline CRun g_Kept;
inline CRun const *g_pKept;

// B-1: a definition that is no coroutine (it returns a future made otherwise): no misuse, its body verified.
TCFuture<int> fg_FutureResult(DMibRunsGivenFunctionInPlace CRun const &_f) { (void)_f(1); return {}; } // C
TCFuture<int> fg_FutureResultStored(DMibRunsGivenFunctionInPlace CRun const &_f) { g_Kept = _f; return {}; } // W stored
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'fg_FutureResultStored' is declared to call the callable it is given only before it return{{.*}}
TCFuture<int> fg_FutureResultLambda(DMibRunsGivenFunctionInPlace CRun const &_f) { int i = _f(1); return [i]() -> TCFuture<int> { co_return i; }(); } // C (a coroutine lambda that doesn't capture it)
TCFuture<int> fg_Coroutine(DMibRunsGivenFunctionInPlace CRun _f) { co_return _f(1); } // W (the misuse: a coroutine)
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_f' is declared to be called by 'fg_Coroutine' only before it returns (DMibRunsGivenFunct{{.*}}
TCFuture<int> fg_Declared(DMibRunsGivenFunctionInPlace CRun const &_f); // W (the misuse: no definition, a future result)
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_f' is declared to be called by 'fg_Declared' only before it returns (DMibRunsGivenFuncti{{.*}}

// B-3: captures by a lambda called in place, each spelling; the same not called in place.
int fg_CaptureCopy(DMibRunsGivenFunctionInPlace CRun _f) { return [_f] { return _f(1); }(); } // C
int fg_CaptureDefault(DMibRunsGivenFunctionInPlace CRun _f) { return [=] { return _f(1); }(); } // C
int fg_CaptureInit(DMibRunsGivenFunctionInPlace CRun _f) { return [g = _f] { return g(1); }(); } // C
int fg_CaptureInitReference(DMibRunsGivenFunctionInPlace CRun const &_f) { return [&r = _f] { return r(1); }(); } // C
int fg_CaptureInitMoved(DMibRunsGivenFunctionInPlace CRun _f) { return [g = fg_Move(_f)] { return g(1); }(); } // C
int fg_LaterCopy(DMibRunsGivenFunctionInPlace CRun _f) { auto l = [_f] { return _f(1); }; return l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'fg_LaterCopy' is declared to call the callable it is given only before it returns (DMibRu{{.*}}
int fg_LaterInit(DMibRunsGivenFunctionInPlace CRun _f) { auto l = [g = _f] { return g(1); }; return l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'fg_LaterInit' is declared to call the callable it is given only before it returns (DMibRu{{.*}}
int fg_LaterInitReference(DMibRunsGivenFunctionInPlace CRun const &_f) { auto l = [&r = _f] { return r(1); }; return l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'fg_LaterInitReference' is declared to call the callable it is given only before it return{{.*}}
int fg_InitReferenceKept(DMibRunsGivenFunctionInPlace CRun const &_f) { return [&r = _f] { g_pKept = &r; return 0; }(); } // W kept through the reference
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'fg_InitReferenceKept' is declared to call the callable it is given only before it returns{{.*}}
int fg_InitCopyStored(DMibRunsGivenFunctionInPlace CRun _f) { return [g = _f] { g_Kept = g; return 0; }(); } // W the copy stored
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'fg_InitCopyStored' is declared to call the callable it is given only before it returns (D{{.*}}

// The credit's capture step: a closure written at an argument bound to a parameter declared so, capturing it by
// reference, is judged in its own body.
int fg_ClosureToDeclared(DMibRunsGivenFunctionInPlace CRun const &_f) { return fg_InPlace([&](int i) { return _f(i); }); } // C
int fg_ClosureToDeclaredByValue(DMibRunsGivenFunctionInPlace CRun const &_f) { return fg_InPlaceByValue([&](int i) { return _f(i); }); } // C
int fg_ClosureToDeclaredNested(DMibRunsGivenFunctionInPlace CRun const &_f) { return fg_InPlace([&](int i) { return fg_InPlace([&](int j) { return _f(i + j); }); }); } // C
int fg_ClosureStoresIt(DMibRunsGivenFunctionInPlace CRun const &_f) { return fg_InPlace([&](int) { g_pKept = &_f; return 0; }); } // W (in the closure)
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'fg_ClosureStoresIt' is declared to call the callable it is given only before it returns ({{.*}}
int fg_ClosureToUndeclared(DMibRunsGivenFunctionInPlace CRun const &_f) { return fg_Other([&](int i) { return _f(i); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'fg_ClosureToUndeclared' is declared to call the callable it is given only before it retur{{.*}}
int fg_ClosureHeld(DMibRunsGivenFunctionInPlace CRun const &_f) { auto l = [&](int i) { return _f(i); }; return fg_InPlace(l); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'fg_ClosureHeld' is declared to call the callable it is given only before it returns (DMib{{.*}}
int fg_ClosureAlsoKept(DMibRunsGivenFunctionInPlace CRun const &_f) { return fg_InPlace(fg_KeepClosure([&](int i) { return _f(i); })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'fg_ClosureAlsoKept' is declared to call the callable it is given only before it returns ({{.*}}
int fg_ClosureCoroutine(DMibRunsGivenFunctionInPlace CRun const &_f) { return fg_InPlace([&](int i) -> TCFuture<int> { co_return _f(i); }); } // W (a coroutine closure runs after a suspension)
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: 'fg_ClosureCoroutine' is declared to call the callable it is given only before it returns {{.*}}
int fg_ClosureByCopy(DMibRunsGivenFunctionInPlace CRun _f) { return fg_InPlace([_f](int i) { return _f(i); }); } // W (a copy into a closure that leaves, as before)
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'fg_ClosureByCopy' is declared to call the callable it is given only before it returns (DM{{.*}}

// B-2, a STATED LIMIT: what the callable's own call returns isn't followed (a call result that refers back to the
// callable is not seen to keep it).
struct CRunSelf { int *m_p; CRunSelf const &operator () (int) const; };
inline CRunSelf const *g_pSelf;
int fg_CallResultKept(DMibRunsGivenFunctionInPlace CRunSelf const &_f) { g_pSelf = &_f(1); return 0; } // W (a stated limit: not reported)
