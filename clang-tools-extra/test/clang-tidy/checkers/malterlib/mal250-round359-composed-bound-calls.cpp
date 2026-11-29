// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 359, held item 4 decided: KEPT follows the bound call into every
// object whose TYPE holds it by containment or can refer to it, as
// Malterlib composes it (malterlib-bound-call-composition.h): `%` gives a
// TCFutureWithExceptionTransformer holding it by value, `+` a TCFuturePack,
// f_Wrap a CNoUnwrapAsyncResult holding a pointer to it. An await, a call
// that gives a future (f_Dispatch, f_Call) or a conversion to a future runs
// it (lines marked // W must warn, // C must stay clean).
#include "malterlib-bound-call-composition.h"
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CPlain { int m_X = 0; };
inline CPlain g_Plain;
DMibStaticStorage inline CPlain const *g_pAnnotated = &g_Plain;
struct CApp : CActor
{
	TCFuture<int> f_Do(DMibStaticStorage CPlain const *_p) { co_await fg_Wait(); co_return _p->m_X; }
};
struct CHandler { void operator () (int) const; };
TCFuture<int> fg_Composed(TCActor<CApp> App)
{
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	co_await (App(&CApp::f_Do, r) % "msg"); // C: awaited
	co_await (App(&CApp::f_Do, r) % "msg").f_Dispatch(); // C: dispatched, a future
	auto Dispatched = (App(&CApp::f_Do, r) % "msg").f_Dispatch(); // C: dispatched in its full expression, a future kept
	co_await (App(&CApp::f_Do, r) % "msg").f_Wrap(); // C: wrapped and awaited
	(App(&CApp::f_Do, r) % "msg") > CHandler(); // C: given on to a handler
	co_await (App(&CApp::f_Do, r) + App(&CApp::f_Do, r)); // C: a pack awaited
	co_await App(&CApp::f_Do, r).f_Wrap(); // C: wrapped and awaited
	auto KeptAnnotated = App(&CApp::f_Do, g_pAnnotated) % "msg"; // C: kept, an lvalue naming an annotated declaration
	co_await fg_Move(KeptAnnotated);
	auto ByValue = App.f_BindByValue<&CApp::f_Do>(r) % "msg"; // C: f_BindByValue copies at the bind
	co_await fg_Move(ByValue);
	co_return co_await fg_Move(Dispatched);
}
TCFuture<int> fg_Kept(TCActor<CApp> App)
{
	CPlain Local;
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	auto Kept = App(&CApp::f_Do, r) % "msg"; // W (not reported by f9e5b751093e): kept in the transformer, which holds it by value
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	p = &Local;
	co_return co_await fg_Move(Kept);
}
TCFuture<int> fg_KeptPack(TCActor<CApp> App)
{
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	auto Pack = App(&CApp::f_Do, r) + App(&CApp::f_Do, g_pAnnotated); // W (not reported by f9e5b751093e): kept in a pack (the first; the second names an annotated declaration)
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	co_await fg_Move(Pack);
	co_return 0;
}
TCFuture<int> fg_KeptWrapped(TCActor<CApp> App)
{
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	auto Wrapped = App(&CApp::f_Do, r).f_Wrap(); // W (not reported by f9e5b751093e): kept by a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	co_await fg_Move(Wrapped);
	auto Twice = (App(&CApp::f_Do, r) % "msg").f_Wrap(); // W (not reported by f9e5b751093e): kept by a pointer to the transformer that holds it
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	co_await fg_Move(Twice);
	co_return 0;
}
auto fg_ReturnedComposed(TCActor<CApp> App)
{
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	return App(&CApp::f_Do, r) % "msg"; // W (not reported by f9e5b751093e): returned in the transformer
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
}
TCFuture<int> fg_ReturnedDispatched(TCActor<CApp> App)
{
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	return (App(&CApp::f_Do, r) % "msg").f_Dispatch(); // C: dispatched in its full expression
}
