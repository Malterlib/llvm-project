// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', SafeCallees: 'CListed', malterlib-coroutine-lambda-call.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', SafeCallees: 'CListed', malterlib-coroutine-lambda-call.Engine: old}}" -- -I %S/Inputs

// Assignment 39 (CONTRACTS.md §2.6, DMibKeepsGivenFunction on the new core): each cell of §2.6 by both engines
// (REDESIGN-STATE.md "Assignment 39" item 1: tools/a39-cells). `// W` = §2.6's text says reported, `// C` = clean.
// Where they differ: K-D1, a copy of a keeper (or of any callable) written as an explicit cast: the old engine reports
// it for its spelling, the new engine looks through it (decided after the first part of Assignment 39): fg_K1, fg_K4,
// fg_K8, fg_K9, fg_P4.
#include "malterlib-concurrency.h"

using NMib::fg_Move;
using NMib::fg_Forward;

struct CRun { TCFuture<int> operator () () const; };
struct CRunVoid { void operator () () const; };
template <typename F> DMibKeepsGivenFunction TCFuture<int> fg_Keeps(F _f);
template <typename F> TCFuture<int> fg_KeepsParameter(int _i, DMibKeepsGivenFunction F _f);
template <typename F> TCFuture<int> fg_Drops(F _f);
template <typename F> TCFuture<int> fg_DropsRef(F const &_f);
template <typename F> void fg_Store(F &&_f) { (void)_f; }
int fg_Count();
template <typename F> struct DMibKeepsGivenFunction TCKeeper
{
	TCKeeper(F _f);
	TCKeeper(TCKeeper const &) = default;
	TCKeeper &operator = (F _f);
	TCKeeper &operator / (F _f);
	TCFuture<int> f_Run();
};
template <typename F> struct TCPlain
{
	TCPlain(F _f);
	TCPlain &operator = (F _f);
	TCPlain &operator / (F _f);
};
struct CListed { template <typename F> CListed &operator / (F &&_f); };
struct DMibKeepsGivenFunction CKeeperClass
{
	CKeeperClass(CRun _f);
	CKeeperClass(CKeeperClass const &_o, int _i = 0);
	CKeeperClass(CKeeperClass &&_o);
	CKeeperClass &operator = (CKeeperClass const &_o);
	template <typename F> CKeeperClass(F &&_f, int _Tag, int _Tag2);
	TCFuture<int> operator () () const;
};
struct CPlainHolder { CRun m_f; };
inline CRun g_Kept;
struct CRunner : CActor
{
	TCFuture<int> f_RunKept(DMibKeepsGivenFunction CRun _f);
	TCFuture<int> f_RunPlain(CRun _f);
};

// (1) Which parameter is kept: the parameter form, the function form, the class form.
DMibKeepsGivenFunction TCFuture<int> fg_FunctionForm(CRun _f) { return fg_Keeps(_f); } // C function form, given to a keeper
DMibKeepsGivenFunction TCFuture<int> fg_FunctionFormW(CRun _f) { return fg_Drops(_f); } // W function form, given to a non-keeper
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:82: warning: 'fg_FunctionFormW' is declared to keep the callable it is given (DMibKeepsGivenFunction), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:82: warning: 'fg_FunctionFormW' is declared to keep the callable it is given (DMibKeepsGivenFunction), {{.*}}
TCFuture<int> fg_ParameterForm(int _i, DMibKeepsGivenFunction CRun _f) { return fg_Keeps(_f); } // C parameter form
TCFuture<int> fg_ParameterFormW(int _i, DMibKeepsGivenFunction CRun _f) { return fg_Drops(_f); } // W parameter form, non-keeper
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:91: warning: 'fg_ParameterFormW' is declared to keep the callable it is given (DMibKeepsGivenFunction),{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:91: warning: 'fg_ParameterFormW' is declared to keep the callable it is given (DMibKeepsGivenFunction),{{.*}}
TCFuture<int> fg_ParameterFormEdge(DMibKeepsGivenFunction CRun _f, CRun _g) { return fg_Drops(_g); } // C edge: only the declared parameter is kept

// C1 (a): the kept parameter of a function declared so.
DMibKeepsGivenFunction TCFuture<int> fg_A1(CRun _f) { return fg_KeepsParameter(1, fg_Move(_f)); } // C (a) parameter form of the callee, through a move
DMibKeepsGivenFunction TCFuture<int> fg_A2(CRun _f) { return fg_DropsRef(_f); } // W (a) a callee taking a reference to const, not declared
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:74: warning: 'fg_A2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:74: warning: 'fg_A2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_A3(CRun _f) { return fg_KeepsParameter(fg_Count(), _f); } // C edge (a) beside another argument

// C1 (b): a constructor or operator = of a class declared so.
DMibKeepsGivenFunction TCFuture<int> fg_B1(CRun _f) { return TCKeeper<CRun>(_f).f_Run(); } // C (b) constructor
DMibKeepsGivenFunction void fg_B2(CRun _f, TCKeeper<CRun> &_k) { _k = _f; } // C (b) operator = of a class declared so
DMibKeepsGivenFunction void fg_B3(CRun _f, TCPlain<CRun> &_k) { _k = _f; } // W (b) operator = of a class not declared so
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:70: warning: 'fg_B3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:70: warning: 'fg_B3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction void fg_B4(CRun _f) { TCPlain<CRun> k(_f); (void)k; } // W (b) constructor of a class not declared so
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:62: warning: 'fg_B4' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:62: warning: 'fg_B4' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}

// C1 (c): a SafeCallees name, by its name, in the credited position.
DMibKeepsGivenFunction TCFuture<int> fg_C1(CRun _f) { return fg_CallSafe(_f); } // C (c) fg_CallSafe's first parameter
TCFuture<int> fg_C2(DMibKeepsGivenFunction CRun _f, CRun _g) { return fg_CallSafe(_g, _f); } // W (c) not in the credited position (the forwarded arguments)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:87: warning: 'fg_C2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:87: warning: 'fg_C2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_C3(CRun _f) { return fg_CallSafe(fg_Move(_f)); } // C edge (c) through a move

// C1 (d): an operator only when its object's class is declared so or listed.
DMibKeepsGivenFunction void fg_D1(CRun _f, TCKeeper<CRun> &_k) { _k / _f; } // C (d) the object's class declared so
DMibKeepsGivenFunction void fg_D2(CRun _f, TCPlain<CRun> &_k) { _k / _f; } // W (d) the object's class not declared so
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:70: warning: 'fg_D2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:70: warning: 'fg_D2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction void fg_D3(CRun _f, CListed &_k) { _k / _f; } // C edge (d) listed (SafeCallees: CListed in this run)

// C1 (e): an actor call whose target's parameter is declared so, temporary of its full expression or by value.
TCFuture<int> fg_E1(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CRun _f) { co_return co_await _Actor(&CRunner::f_RunKept, fg_Move(_f)); } // C (e) awaited in place
TCFuture<int> fg_E2(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CRun _f) { co_return co_await _Actor(&CRunner::f_RunPlain, fg_Move(_f)); } // W (e) target parameter not declared
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:128: warning: 'fg_E2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:128: warning: 'fg_E2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
auto fg_E3(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CRun _f) { auto Call = _Actor(&CRunner::f_RunKept, fg_Move(_f)); return Call; } // W edge (e) a kept by-reference bound call
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:111: warning: 'fg_E3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:111: warning: 'fg_E3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
auto fg_E4(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CRun _f) { return _Actor.f_BindByValue<&CRunner::f_RunKept>(_f); } // C edge (e) f_BindByValue copies

// C2: called in co_await f(args) in a coroutine that takes f by value, awaiting a FutureTypes value.
DMibKeepsGivenFunction TCFuture<int> fg_Await1(CRun _f) { co_return co_await _f(); } // C C2
DMibKeepsGivenFunction TCFuture<int> fg_Await2(CRun _f) { auto Future = _f(); co_return co_await fg_Move(Future); } // W C2: the call and the await in two full expressions
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:73: warning: 'fg_Await2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:73: warning: 'fg_Await2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_Await3(CRun _f) { co_return co_await fg_Move(_f)(); } // C edge C2 through a move
DMibKeepsGivenFunction TCFuture<int> fg_NotCoroutineCall(CRun _f) { return _f(); } // W called and let go while its result still runs (not a coroutine)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:76: warning: 'fg_NotCoroutineCall' is declared to keep the callable it is given (DMibKeepsGivenFunction{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:76: warning: 'fg_NotCoroutineCall' is declared to keep the callable it is given (DMibKeepsGivenFunction{{.*}}

// Coroutines by value and by reference.
DMibKeepsGivenFunction TCFuture<int> fg_CoRef(CRun const &_f) { co_return co_await _f(); } // W a coroutine taking it by reference (at the parameter)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: 'fg_CoRef' is declared to keep the callable it is given (DMibKeepsGivenFunction), but it i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:59: warning: 'fg_CoRef' is declared to keep the callable it is given (DMibKeepsGivenFunction), but it i{{.*}}
template <typename F> DMibKeepsGivenFunction TCFuture<int> fg_CoForward(F &&_f) { co_return co_await _f(); } // W edge a forwarding reference bound to an lvalue
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:77: warning: 'fg_CoForward' is declared to keep the callable it is given (DMibKeepsGivenFunction), but {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:77: warning: 'fg_CoForward' is declared to keep the callable it is given (DMibKeepsGivenFunction), but {{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_CoValue(CRun _f) { co_await fg_Keeps(fg_Move(_f)); co_return 0; } // C by value, given on

// The leaving forms (4): a store, a return, a leaving capture, a non-vouching parameter, a bound call that escapes.
DMibKeepsGivenFunction void fg_L1(CRun _f) { g_Kept = _f; } // W a store
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:55: warning: 'fg_L1' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'fg_L1' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction CRun fg_L2(CRun _f) { return _f; } // W a return
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:53: warning: 'fg_L2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:53: warning: 'fg_L2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction void fg_L3(CRun _f) { fg_Store([_f] { return _f(); }); } // W a capture by copy in a closure that leaves
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'fg_L3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'fg_L3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction void fg_L4(CRun _f) { fg_Store([&_f] { return _f(); }); } // W a capture by reference in a closure that leaves
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'fg_L4' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'fg_L4' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_L5(CRun _f) { return [&] { return fg_Keeps(_f); }(); } // C edge a lambda called in place, judged through its captures
DMibKeepsGivenFunction TCFuture<int> fg_L6(CRun _f) { return [&] { return fg_Drops(_f); }(); } // W a lambda called in place giving it to a non-keeper
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:84: warning: 'fg_L6' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:84: warning: 'fg_L6' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction void fg_L7(CRun _f) { CPlainHolder H{_f}; (void)H; } // W aggregate of a class not declared so
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:61: warning: 'fg_L7' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:61: warning: 'fg_L7' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction void fg_L8(CRun _f) { CRun *p = &_f; (void)p; } // W an address-of is not a move
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'fg_L8' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'fg_L8' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction void fg_L9(CRun _f) { CRun Copy = _f; (void)Copy; } // W a copy into a local
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:58: warning: 'fg_L9' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:58: warning: 'fg_L9' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}

// Copies of keepers.
DMibKeepsGivenFunction TCFuture<int> fg_K1(CKeeperClass _f) { return fg_Keeps(CKeeperClass(_f)); } // C a copy constructor looked through
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:79: warning: 'fg_K1' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_K2(CKeeperClass _f) { return fg_Keeps(CKeeperClass(_f, 1)); } // W a copy constructor given more
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:92: warning: 'fg_K2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:92: warning: 'fg_K2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_K3(CKeeperClass _f) { CKeeperClass Other(CRun{}); Other = _f; return fg_Keeps(Other); } // W a copy assignment doesn't vouch
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:99: warning: 'fg_K3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:99: warning: 'fg_K3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_K4(CKeeperClass _f) { return fg_Keeps(CKeeperClass(fg_Move(_f))); } // C edge a move constructor looked through
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:79: warning: 'fg_K4' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_K5(CKeeperClass _f) { return fg_Keeps(CKeeperClass(_f, 1, 2)); } // W a forwarding constructor given more
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:92: warning: 'fg_K5' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:92: warning: 'fg_K5' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_K6(CKeeperClass _f) { return fg_Keeps(_f); } // C an implicit copy into the keeper's parameter
DMibKeepsGivenFunction TCFuture<int> fg_K7(CKeeperClass _f) { return fg_Keeps(CKeeperClass{_f}); } // C a copy written with braces
DMibKeepsGivenFunction TCFuture<int> fg_K8(CKeeperClass _f) { return fg_Keeps(static_cast<CKeeperClass>(_f)); } // C a copy written as a cast
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:79: warning: 'fg_K8' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_K9(CRun _f) { return fg_Keeps(CRun(_f)); } // C a copy of a callable that isn't a keeper, written as a functional cast
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:71: warning: 'fg_K9' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}

// The class form: the constructors and operators of a class declared so are trusted, not verified.
struct DMibKeepsGivenFunction CClassForm
{
	CClassForm(CRun _f) { g_Kept = _f; } // C a constructor of a class declared so (trusted)
	CClassForm &operator / (CRun _f) { g_Kept = _f; return *this; } // C an operator of it (trusted)
	void f_Member(CRun _f) { g_Kept = _f; } // C edge a member function not covered by the class form
};

// The function form: none or several parameters that can hold a callable (a misuse, §4).
DMibKeepsGivenFunction void fg_None(int _i); // W misuse: no parameter
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:29: warning: 'fg_None' is declared to keep the callable it is given (DMibKeepsGivenFunction), but has n{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:29: warning: 'fg_None' is declared to keep the callable it is given (DMibKeepsGivenFunction), but has n{{.*}}
DMibKeepsGivenFunction void fg_Several(CRun _f, CRun _g); // W misuse: two parameters
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:29: warning: 'fg_Several' is declared to keep the callable it is given (DMibKeepsGivenFunction), but ha{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:29: warning: 'fg_Several' is declared to keep the callable it is given (DMibKeepsGivenFunction), but ha{{.*}}
DMibKeepsGivenFunction void fg_OnePack(CRun _f, auto... p_Params) { g_Kept = _f; } // W edge a pack never counts: one parameter, verified
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:78: warning: 'fg_OnePack' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:78: warning: 'fg_OnePack' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}

// More edges and the premises' tests.
template <typename F> TCFuture<int> fg_KeepsLater(F _f);
template <typename F> DMibKeepsGivenFunction TCFuture<int> fg_KeepsLater(F _f); // a later declaration only: a misuse
DMibKeepsGivenFunction TCFuture<int> fg_P1(CRun _f) { return fg_KeepsLater(_f); } // W P1 a callee declared so only later
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:76: warning: 'fg_P1' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:76: warning: 'fg_P1' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
struct CVirtualBase { virtual TCFuture<int> f_Take(DMibKeepsGivenFunction CRun _f) = 0; };
struct CVirtualDerived : CVirtualBase { TCFuture<int> f_Take(CRun _f) override; }; // the override not declared alike (a misuse at it)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:55: warning: 'f_Take' isn't declared to keep the callable it is given (DMibKeepsGivenFunction) as 'f_Ta{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'f_Take' isn't declared to keep the callable it is given (DMibKeepsGivenFunction) as 'f_Ta{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_P1b(CRun _f, CVirtualBase &_o) { return _o.f_Take(_f); } // C P1 a virtual call through the declared base
DMibKeepsGivenFunction TCFuture<int> fg_P1c(CRun _f, CVirtualDerived &_o) { return _o.f_Take(_f); } // W P1 through the override not declared
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:94: warning: 'fg_P1c' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' c{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:94: warning: 'fg_P1c' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' c{{.*}}
TCFuture<int> fg_CallSafeUser(CRun _f); // P3 a user function whose name isn't listed
DMibKeepsGivenFunction TCFuture<int> fg_P3(CRun _f) { return fg_CallSafeUser(_f); } // W P3 a name not on the list
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:78: warning: 'fg_P3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:78: warning: 'fg_P3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
struct DMibKeepsGivenFunction CKeeperBase { CKeeperBase(CRun _f); TCFuture<int> operator () () const; };
struct CKeeperDerived : CKeeperBase { using CKeeperBase::CKeeperBase; };
DMibKeepsGivenFunction TCFuture<int> fg_P4(CKeeperDerived _f) { return fg_Keeps(CKeeperBase(_f)); } // C P4 a keeper constructed from a keeper of a derived class (sliced): a copy of a keeper
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:81: warning: 'fg_P4' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_P4b(CKeeperDerived _f) { return fg_Keeps<CKeeperBase>(_f); } // C P4 sliced implicitly into the keeper's parameter
DMibKeepsGivenFunction TCFuture<int> fg_P4c(CKeeperDerived _f) { CKeeperBase Copy(_f); return fg_Keeps(fg_Move(Copy)); } // W P4 sliced into a local
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:83: warning: 'fg_P4c' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' c{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:78: warning: 'fg_P4c' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' c{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_P5(CRun _f) { co_await fg_Move(_f)(); co_return 0; } // C P5 awaited through a move
DMibKeepsGivenFunction TCFuture<int> fg_P6(CRun _f) { auto l = [&] { return fg_Keeps(_f); }; return l(); } // W P6 a lambda kept in a local and called (not in place)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:65: warning: 'fg_P6' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:65: warning: 'fg_P6' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_P7(CRun _f) { return fg_Keeps(fg_Forward<CRun &>(_f)); } // C P7 through a recognised forward
DMibKeepsGivenFunction TCFuture<int> fg_P8(TCActor<CRunner> _Actor, CRun _f); // (function form: two callables, a misuse)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:38: warning: 'fg_P8' is declared to keep the callable it is given (DMibKeepsGivenFunction), but has 2 p{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:38: warning: 'fg_P8' is declared to keep the callable it is given (DMibKeepsGivenFunction), but has 2 p{{.*}}
TCFuture<int> fg_P9(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CRun _f) { return _Actor(&CRunner::f_RunKept, fg_Move(_f)); } // C (e) returned from a future-returning function: converted there

void fg_Instantiate(TCActor<CRunner> _Actor, CRun _f, CKeeperClass _k, TCKeeper<CRun> &_kk, TCPlain<CRun> &_pk, CListed &_l)
{
	(void)fg_CoForward(_f);
	fg_OnePack(_f, 1, 2);
}
