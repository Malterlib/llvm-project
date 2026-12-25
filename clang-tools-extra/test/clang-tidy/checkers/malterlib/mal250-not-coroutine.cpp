// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call,malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibNotCoroutine (R355 (c)): a function whose result type has a promise may be a coroutine, by its declaration, whether its body is
// seen or not, and what it is declared isn't credited, unless it is declared to be none. That is held to where it is defined.
// W: reported, C: clean; each form with the body in sight (...S) and only declared (...D).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
using namespace NMib::NConcurrency;
struct CRun { int operator () (int) const; };

// Credited: declared to be none.
DMibNotCoroutine TCFuture<int> fg_NotS(DMibRunsGivenFunctionInPlace CRun const &_f) { (void)_f(1); return TCFuture<int>(); }
int fg_OuterNotS(DMibRunsGivenFunctionInPlace CRun const &_f) { (void)fg_NotS(_f); return 0; } // C
DMibNotCoroutine TCFuture<int> fg_NotD(DMibRunsGivenFunctionInPlace CRun const &_f);
int fg_OuterNotD(DMibRunsGivenFunctionInPlace CRun const &_f) { (void)fg_NotD(_f); return 0; } // C
template <typename T> struct TCGives { DMibNotCoroutine TCFuture<T> f_Run(DMibRunsGivenFunctionInPlace CRun const &_f); };
int fg_OuterMember(TCGives<int> &_g, DMibRunsGivenFunctionInPlace CRun const &_f) { (void)_g.f_Run(_f); return 0; } // C

// Not credited: it may be one.
TCFuture<int> fg_MayS(DMibRunsGivenFunctionInPlace CRun const &_f) { (void)_f(1); return TCFuture<int>(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_f' is declared DMibRunsGivenFunctionInPlace, but what 'fg_MayS' returns is a type with a promise, so by its declaration it may be a corouti{{.*}}
int fg_OuterMayS(DMibRunsGivenFunctionInPlace CRun const &_f) { (void)fg_MayS(_f); return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'fg_OuterMayS' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here {{.*}}
TCFuture<int> fg_MayD(DMibRunsGivenFunctionInPlace CRun const &_f); // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_f' is declared DMibRunsGivenFunctionInPlace, but what 'fg_MayD' returns is a type with a promise, so by its declaration it may be a corouti{{.*}}
int fg_OuterMayD(DMibRunsGivenFunctionInPlace CRun const &_f) { (void)fg_MayD(_f); return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'fg_OuterMayD' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here {{.*}}

// No promise in the result: no coroutine, and credited without it.
int fg_NumberS(DMibRunsGivenFunctionInPlace CRun const &_f) { return _f(1); }
int fg_OuterNumberS(DMibRunsGivenFunctionInPlace CRun const &_f) { return fg_NumberS(_f); } // C
TCFuture<int> &fg_ReferenceD(DMibRunsGivenFunctionInPlace CRun const &_f);
int fg_OuterReferenceD(DMibRunsGivenFunctionInPlace CRun const &_f) { (void)fg_ReferenceD(_f); return 0; } // C

// Held to where it is defined.
DMibNotCoroutine TCFuture<int> fg_Returns(int _v) { co_return _v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'fg_Returns' is declared to be no coroutine (DMibNotCoroutine), but its body is one (it has a co_await, co_yield or co_return): callers credi{{.*}}
DMibNotCoroutine TCFuture<int> fg_Awaits(int _v) { co_await fg_Returns(_v); co_return _v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'fg_Awaits' is declared to be no coroutine (DMibNotCoroutine), but its body is one (it has a co_await, co_yield or co_return): callers credit{{.*}}
DMibNotCoroutine TCFuture<int> fg_Later(int _v);
TCFuture<int> fg_Later(int _v) { co_return _v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'fg_Later' is declared to be no coroutine (DMibNotCoroutine), but its body is one (it has a co_await, co_yield or co_return): callers credit {{.*}}
template <typename T> DMibNotCoroutine TCFuture<T> fg_Instantiated(T _v) { co_return _v; } // W once
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'fg_Instantiated' is declared to be no coroutine (DMibNotCoroutine), but its body is one (it has a co_await, co_yield or co_return): callers {{.*}}
template TCFuture<int> fg_Instantiated<int>(int);
template TCFuture<long> fg_Instantiated<long>(long);
struct CWorks { DMibNotCoroutine TCFuture<int> f_Work(int _v); DMibNotCoroutine static TCFuture<int> fs_Gives(); };
TCFuture<int> CWorks::f_Work(int _v) { co_return _v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'f_Work' is declared to be no coroutine (DMibNotCoroutine), but its body is one (it has a co_await, co_yield or co_return): callers credit wh{{.*}}
TCFuture<int> CWorks::fs_Gives() { return TCFuture<int>(); } // C
template <typename T> struct TCWorks { DMibNotCoroutine TCFuture<T> f_Work(T _v); };
template <typename T> TCFuture<T> TCWorks<T>::f_Work(T _v) { co_return _v; } // W once
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'f_Work' is declared to be no coroutine (DMibNotCoroutine), but its body is one (it has a co_await, co_yield or co_return): callers credit wh{{.*}}
template struct TCWorks<int>;
template struct TCWorks<long>;
inline auto g_fMarked = [] DMibNotCoroutine () -> TCFuture<int> { co_return 1; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'operator()' is declared to be no coroutine (DMibNotCoroutine), but its body is one (it has a co_await, co_yield or co_return): callers credi{{.*}}
inline auto g_fGives = [] DMibNotCoroutine () -> TCFuture<int> { return TCFuture<int>(); }; // C
DMibNotCoroutine TCFuture<int> fg_InClosure() { auto fRun = []() -> TCFuture<int> { co_return 1; }; return fRun(); } // C the closure is one

// Says nothing.
DMibNotCoroutine int fg_Number(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'fg_Number' is declared to be no coroutine (DMibNotCoroutine), but it returns 'int', for which there is no promise, so that it can't be one: {{.*}}
DMibNotCoroutine TCFuture<int> &fg_Reference(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'fg_Reference' is declared to be no coroutine (DMibNotCoroutine), but it returns 'TCFuture<int> &', for which there is no promise, so that it{{.*}}
template <typename T> DMibNotCoroutine T fg_Any() { return T(); } // C it is one that can be for a future
template int fg_Any<int>();
template TCFuture<int> fg_Any<TCFuture<int>>();
template <typename T> DMibNotCoroutine int fg_AnyNumber(T _v) { return 1; } // W once
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'fg_AnyNumber' is declared to be no coroutine (DMibNotCoroutine), but it returns 'int', for which there is no promise, so that it can't be on{{.*}}
template int fg_AnyNumber<int>(int);
template int fg_AnyNumber<long>(long);

// Where it is first declared, and alike on an override.
TCFuture<int> fg_StatedLater(DMibRunsGivenFunctionInPlace CRun const &_f); // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_f' is declared DMibRunsGivenFunctionInPlace, but what 'fg_StatedLater' returns is a type with a promise, so by its declaration it may be a {{.*}}
DMibNotCoroutine TCFuture<int> fg_StatedLater(DMibRunsGivenFunctionInPlace CRun const &_f); // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'fg_StatedLater' is declared to be no coroutine (DMibNotCoroutine) here, but not where it is first declared, so the calls that see only that {{.*}}
int fg_OuterStatedLater(DMibRunsGivenFunctionInPlace CRun const &_f) { (void)fg_StatedLater(_f); return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'fg_OuterStatedLater' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kep{{.*}}
struct CBase { DMibNotCoroutine virtual TCFuture<int> f_Run(); DMibNotCoroutine virtual TCFuture<int> f_Alike(); virtual TCFuture<int> f_May(); };
struct CDerived : CBase
{
	TCFuture<int> f_Run() override; // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'f_Run' isn't declared to be no coroutine (DMibNotCoroutine) as 'f_Run', which it overrides, is; declare them the same{{.*}}
	DMibNotCoroutine TCFuture<int> f_Alike() override; // C
	DMibNotCoroutine TCFuture<int> f_May() override; // C a caller through the base credits less
};
// On what it isn't for.
void fg_Parameter(DMibNotCoroutine TCFuture<int> _Future); // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_Future' is declared with an annotation ('malterlib-not-coroutine') on a declaration kind it isn't for: it credits nothing; see the annotati{{.*}}
struct CMember { DMibNotCoroutine TCFuture<int> m_Future; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Future' is declared with an annotation ('malterlib-not-coroutine') on a declaration kind it isn't for: it credits nothing; see the annotat{{.*}}

// Each word that isn't credited of what may be a coroutine is reported where it is written, a body seen or not: nothing is dropped
// without a word. (On what is one by its body it is a misuse, as before.)
struct CItem { int m_v = 0; TCFuture<int> m_Future; };
thread_local TCFuture<int> t_Future;
struct CWords
{
	DMibReturnsPart() TCFuture<int> f_PartD(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'f_PartD' is declared to return a part of what it is given (DMibReturnsPart), but it returns 'TCFuture<int>', which can't refer to anything{{.*}}
	DMibReturnsPart() TCFuture<int> f_PartS() { return m_Item.m_Future; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'f_PartS' is declared to return a part of what it is given (DMibReturnsPart), but it returns 'TCFuture<int>', which can't refer to anything{{.*}}
	DMibNotCoroutine DMibReturnsPart() TCFuture<int> *f_PartNot(); // W no promise in a pointer: the word says nothing
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'f_PartNot' is declared to be no coroutine (DMibNotCoroutine), but it returns 'TCFuture<int> *', for which there is no promise, so that it ca{{.*}}
	DMibReturnsReachable() TCFuture<int> f_ReachableD(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'f_ReachableD' is declared DMibReturnsReachable, but what it returns is a type with a promise, so by its declaration it may be a coroutine, a{{.*}}
	DMibNotCoroutine DMibReturnsReachable() TCFuture<int> f_ReachableNot(); // C
	CItem m_Item;
};
// What the result can't be or hold is reported as that, not as what DMibNotCoroutine would answer.
TCFuture<int> fg_PartOfFuture(DMibReturnsPart() CItem const &_Item); // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_Item' is declared to be what 'fg_PartOfFuture' returns a part of (DMibReturnsPart), but 'fg_PartOfFuture' returns 'TCFuture<int>', which ca{{.*}}
DMibNotCoroutine TCFuture<int> fg_PartOfFutureNot(DMibReturnsPart() CItem const &_Item); // W the same
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_Item' is declared to be what 'fg_PartOfFutureNot' returns a part of (DMibReturnsPart), but 'fg_PartOfFutureNot' returns 'TCFuture<int>', wh{{.*}}
TCFuture<int *> fg_PartInFuture(DMibReturnsPart() CItem const &_Item); // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_Item' is declared DMibReturnsPart, but what 'fg_PartInFuture' returns is a type with a promise, so by its declaration it may be a coroutine{{.*}}
DMibNotCoroutine TCFuture<int *> fg_PartInFutureNot(DMibReturnsPart() CItem const &_Item); // C
TCFuture<int> fg_NotGivenBackD(DMibNotGivenBack CItem const &_Item); // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_Item' is declared DMibNotGivenBack, but what 'fg_NotGivenBackD' returns is a type with a promise, so by its declaration it may be a corouti{{.*}}
TCFuture<int> fg_NotGivenBackS(DMibNotGivenBack CItem const &_Item) { (void)_Item.m_v; return TCFuture<int>(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_Item' is declared DMibNotGivenBack, but what 'fg_NotGivenBackS' returns is a type with a promise, so by its declaration it may be a corouti{{.*}}
DMibNotCoroutine TCFuture<int> fg_NotGivenBackNot(DMibNotGivenBack CItem const &_Item); // C
TCFuture<int> fg_ReachableD(DMibReturnsReachable() CItem &_Item); // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_Item' is declared DMibReturnsReachable, but what 'fg_ReachableD' returns is a type with a promise, so by its declaration it may be a corout{{.*}}
DMibNotCoroutine TCFuture<int> fg_ReachableNot(DMibReturnsReachable() CItem &_Item); // C
TCFuture<int> fg_AdvancesD(DMibAdvancesWithin char const *&_p); // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_p' is declared DMibAdvancesWithin, but what 'fg_AdvancesD' returns is a type with a promise, so by its declaration it may be a coroutine, a{{.*}}
DMibNotCoroutine TCFuture<int> fg_AdvancesNot(DMibAdvancesWithin char const *&_p); // C
DMibReturnsThreadLocal TCFuture<int> fg_ThreadD(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'fg_ThreadD' is declared DMibReturnsThreadLocal, but what it returns is a type with a promise, so by its declaration it may be a coroutine, a{{.*}}
DMibReturnsThreadLocal TCFuture<int> fg_CoThread() { co_return 1; } // W a misuse
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'fg_CoThread' is a coroutine declared DMibReturnsThreadLocal, which on a coroutine is a misuse: what its future gives crosses a suspension, a{{.*}}
TCFuture<int> fg_CoInPlace(DMibRunsGivenFunctionInPlace CRun const &_f) { co_return _f(1); } // W a misuse
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_f' is declared to be called by 'fg_CoInPlace' only before it returns (DMibRunsGivenFunctionInPlace), but 'fg_CoInPlace' is a coroutine, on {{.*}}
// Of a template, on what an instantiation returns, once, where the word is written.
template <typename T> TCFuture<T> fg_Declared(DMibRunsGivenFunctionInPlace CRun const &_f, T _v); // W once
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_f' is declared DMibRunsGivenFunctionInPlace, but what 'fg_Declared' returns is a type with a promise, so by its declaration it may be a cor{{.*}}
template <typename T> TCFuture<T> fg_Declared(CRun const &_f, T _v) { (void)_f(1); return TCFuture<T>(); }
template TCFuture<int> fg_Declared<int>(CRun const &, int);
template TCFuture<long> fg_Declared<long>(CRun const &, long);
template <typename T> DMibNotCoroutine TCFuture<T> fg_DeclaredNot(DMibRunsGivenFunctionInPlace CRun const &_f, T _v); // C
template <typename T> TCFuture<T> fg_DeclaredNot(CRun const &_f, T _v) { (void)_f(1); return TCFuture<T>(); }
template TCFuture<int> fg_DeclaredNot<int>(CRun const &, int);
// Held to its word where it is declared to be none: what it keeps is reported.
inline CRun const *g_pKept = nullptr;
DMibNotCoroutine TCFuture<int> fg_Keeps(DMibRunsGivenFunctionInPlace CRun const &_f) { g_pKept = &_f; return TCFuture<int>(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'fg_Keeps' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or c{{.*}}
