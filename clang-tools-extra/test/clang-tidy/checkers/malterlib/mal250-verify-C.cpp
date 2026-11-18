// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', SafeCallees: 'CListed'}}" -- -I %S/Inputs

// VERIFY-GRAMMAR C, the body of a function declared DMibKeepsGivenFunction:
// one case for each line of the list (accepted, marked C) and one for each
// "otherwise" family (reported, marked W).
#include "malterlib-concurrency.h"

using NMib::fg_Move;
using NMib::fg_Forward;

template <typename F> DMibKeepsGivenFunction TCFuture<int> fg_Keeps(F _f);
template <typename F> TCFuture<int> fg_Drops(F _f);
template <typename F> TCFuture<int> fg_Variadic(int, ...);
TCFuture<int> fg_Pointer(TCFuture<int> (*_f)());
template <typename F> struct DMibKeepsGivenFunction TCKeeper
{
	TCKeeper(F _f) : m_f(fg_Move(_f)) {} // C a constructor of a class declared so isn't verified (trusted)
	TCFuture<int> f_Run();
	F m_f;
};
template <typename F> struct TCPlain
{
	TCPlain(F _f);
	TCFuture<int> f_Run();
};
struct CNotFuture { bool await_ready(); void await_suspend(auto); int await_resume(); };

// C1: given on to what vouches for it.
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_GivesOn(F _f, bool _b)
{
	if (_b)
		return fg_Keeps(fg_Move(_f)); // C a function declared so, through a recognised move
	if (!_b)
		return fg_CallSafe(_f); // C a still-listed safe callee, its first parameter
	return TCKeeper<F>(fg_Forward<F>(_f)).f_Run(); // C a constructor of a class declared so
}

// C2: called and awaited in one expression in a coroutine that takes it by
// value.
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_Awaits(F _f)
{
	int Value = co_await _f(); // C
	Value += co_await fg_Move(_f)(); // C through a recognised move
	co_return Value;
}
DMibKeepsGivenFunction TCFuture<int> fg_AwaitsPointer(TCFuture<int> (*_f)())
{
	co_return co_await _f(); // C a function pointer by value
}
DMibKeepsGivenFunction TCFuture<int> fg_InPlace(TCFuture<int> (*_f)())
{
	return [&] { return fg_Keeps(_f); }(); // C a use in a lambda called in place, through its capture
}

// Otherwise: reported.
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_LetsGo(F _f, bool _b)
{
	if (_b)
		return _f(); // W called and let go
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'fg_LetsGo' is declared to keep the callable it is given (DM{{.*}}
	if (!_b)
		return fg_Drops(fg_Move(_f)); // W given to what doesn't vouch
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'fg_LetsGo' is declared to keep the callable it is given (DM{{.*}}
	if (_b == _b)
		return fg_CallSafe([](F cb) { return cb(); }, fg_Move(_f)); // W fg_CallSafe's second parameter
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'fg_LetsGo' is declared to keep the callable it is given (DM{{.*}}
	if (_b != _b)
		return fg_Variadic<F>(1, _f); // W handed into `...`
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'fg_LetsGo' is declared to keep the callable it is given (DM{{.*}}
	if (!_b == _b)
		return fg_Keeps(&_f); // W an address isn't a move
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'fg_LetsGo' is declared to keep the callable it is given (DM{{.*}}
	auto &rAlias = _f; // W a local alias
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'fg_LetsGo' is declared to keep the callable it is given (DM{{.*}}
	(void)rAlias;
	auto fLater = [_f] { return _f(); }; // W captured by a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'fg_LetsGo' is declared to keep the callable it is given (DM{{.*}}
	(void)fLater;
	return TCPlain<F>(fg_Move(_f)).f_Run(); // W a class not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'fg_LetsGo' is declared to keep the callable it is given (DM{{.*}}
}
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_Splits(F _f)
{
	auto Started = _f(); // W called and awaited in two statements
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'fg_Splits' is declared to keep the callable it is given (DM{{.*}}
	co_return co_await fg_Move(Started);
}
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_ByReference(F &_f)
{
	co_return co_await _f(); // W not held by value in the frame
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'fg_ByReference' is declared to keep the callable it is give{{.*}}
}
DMibKeepsGivenFunction TCFuture<int> fg_NotFuture(CNotFuture (*_f)())
{
	co_return co_await _f(); // W what is awaited isn't a future
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'fg_NotFuture' is declared to keep the callable it is given {{.*}}
}
struct CBase { TCFuture<int> operator () () const; };
struct CDerived : CBase {};
DMibKeepsGivenFunction TCFuture<int> fg_Inherited(CDerived _f)
{
	return _f(); // W an inherited call operator: it holds a callable
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Inherited' is declared to keep the callable it is given {{.*}}
}

// Verified as written: a template that is never instantiated, also with a
// type that doesn't depend on its parameters (round 321 V67).
using FRun = TCFuture<int> (*)();
template <typename Unused>
DMibKeepsGivenFunction TCFuture<int> fg_NeverInstantiated(FRun _f)
{
	return _f(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_NeverInstantiated' is declared to keep the callable it i{{.*}}
}
template <typename T>
struct TCApp
{
	template <typename F>
	DMibKeepsGivenFunction TCFuture<int> f_Wrapper(F _f)
	{
		return fg_Drops(fg_Move(_f)); // W a member template of a class template
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'f_Wrapper' is declared to keep the callable it is given (DM{{.*}}
	}
};

// Round 321 V68, V72, V74, V75, V77.
struct CTemplateCall { template <typename... T> TCFuture<int> operator () (T...) const; };
DMibKeepsGivenFunction TCFuture<int> fg_TemplateOperator(CTemplateCall _f)
{
	return _f(); // W V68 a template call operator: it holds a callable
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_TemplateOperator' is declared to keep the callable it is{{.*}}
}
struct DMibKeepsGivenFunction CPlus { template <typename F> friend TCFuture<int> operator + (F, int); };
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_Receiver(F _f)
{
	return _f + 1; // W V72 not a parameter of a callee
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Receiver' is declared to keep the callable it is given ({{.*}}
}
struct CListed { template <typename F> CListed(F); TCFuture<int> f_Run(); };
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_ListedType(F _f)
{
	return CListed(fg_Move(_f)).f_Run(); // C V74 a constructor of a type still listed
}
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_Conditional(F _f, F _g, bool _b)
{
	return fg_Keeps(_b ? _f : _g); // W V75 a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'fg_Conditional' is declared to keep the callable it is give{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'fg_Conditional' is declared to keep the callable it is give{{.*}}
}
template <typename F>
DMibKeepsGivenFunction TCFuture<int> fg_Named(F _f)
{
	co_return co_await _f.operator()(); // C V77 the call operator named
}
