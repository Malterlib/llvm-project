// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 321 CREDIT shapes C32-C35 and DECLARATION D08 of DMibKeepsGivenFunction: credit follows the first declaration, a specialization's own declaration, a constructor's parameter (not aggregate initialization, not ...), before the rules of listed names (lines marked // W must warn, // C must stay clean)
#include "malterlib-concurrency.h"
TCFuture<int> pause();
void detach(TCFuture<int>);

// D08: annotated only on the definition.
template <class F> TCFuture<int> late(F);
template <class F> DMibKeepsGivenFunction TCFuture<int> late(F f) { return f(); } // W (verified in its own body)
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'late' is declared to keep the callable it is given (DMibKee{{.*}}
template <class F> TCFuture<int> unkept(F f) { return f(); }
template <class F> DMibKeepsGivenFunction TCFuture<int> early(F f) { co_return co_await f(); }

// C32: specializations.
template <class T> struct DMibKeepsGivenFunction Box
{
	template <class F> Box(F) {}
};
template <> struct Box<int>
{
	template <class F> Box(F f) { detach(f()); }
};
template <class T> struct Box<T *>
{
	template <class F> Box(F f) { detach(f()); }
};
template <class F> TCFuture<int> fg_Run(F f);
template <> TCFuture<int> fg_Run<int>(int f);
template <class F> DMibKeepsGivenFunction TCFuture<int> fg_RunKept(F f) { co_return co_await f(); }
template <> TCFuture<int> fg_RunKept<TCFuture<int> (*)()>(TCFuture<int> (*f)()) { return f(); } // C (not annotated itself: not verified, not credited)
TCFuture<int> fg_Plain();
using FCallback = NMib::NFunction::TCFunction<TCFuture<int> ()>;
template <> TCFuture<int> fg_RunKept<FCallback>(FCallback f) { return f(); } // C (not annotated itself: not verified)
template <> DMibKeepsGivenFunction TCFuture<int> fg_Run<FCallback>(FCallback f) { return f(); } // W (verified: annotated itself)
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'fg_Run<NMib::NFunction::TCFunction<NMib::NConcurrency::TCFu{{.*}}
struct CDispatcher
{
	template <class F> DMibKeepsGivenFunction TCFuture<int> f_DispatchWithReturn(int, F f) { co_return co_await f(); }
};

// C33: aggregate.
template <class F> struct DMibKeepsGivenFunction TCRefKeeper
{
	F const &m_f;
};

// C34: by ellipsis.
struct DMibKeepsGivenFunction CEllipsis
{
	CEllipsis(...);
};
struct CEllipsisCtor
{
	DMibKeepsGivenFunction CEllipsisCtor(...); // W (no parameter that can hold a callable: which one it keeps isn't told)
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'CEllipsisCtor' is declared to keep the callable it is given (DMibK{{.*}}
};
struct CNamedCtor
{
	template <class F> DMibKeepsGivenFunction CNamedCtor(F) {}
	TCFunction<TCFuture<int> ()> m_f;
};

// C35: legacy names.
struct CHolder
{
	template <class F> DMibKeepsGivenFunction CHolder &operator=(F f) { (void)fg_CallSafe(fg_Move(f)); return *this; }
};
struct COther
{
	CHolder op;
};

void test(int n, COther &o)
{
	auto f = [n]() -> TCFuture<int> { co_await pause(); co_return n; };
	detach(late(f)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
	detach(unkept(f)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
	detach(early(f)); // C
	Box<int> explicit_specialization(f); // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
	Box<int *> partial_specialization(f); // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
	Box<char> primary(f); // C
	(void)TCRefKeeper<decltype(f)>{f}.m_f(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
	CEllipsis e(f); // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
	CEllipsisCtor e2(f); // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
	CNamedCtor e3(f); // C
	detach(fg_RunKept(&fg_Plain)); // C (a function pointer captures nothing)
	o.op = f; // C
	detach(fg_RunKept<FCallback>(f)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
	detach(fg_Run<FCallback>(f)); // C
	o.op.operator=(f); // C
	CDispatcher D;
	detach(D.f_DispatchWithReturn(1, f)); // W a listed name is judged by its name, before its annotation (round 323, keeps 3)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
}
