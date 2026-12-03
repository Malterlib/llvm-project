// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 357, static-storage findings 1 and 2: whether a bound actor call is
// KEPT is an ALLOW-LIST of where it is a temporary of its full expression
// (the operand of co_await, through parentheses and recognised moves; the
// object or an argument of a call; a discarded value). In every other
// context it is kept, and of a form that holds references an argument is
// proven only by an lvalue naming an annotated declaration: a prvalue
// proves nothing, its temporary is gone when the call runs (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CPlain { int m_X = 0; };
inline CPlain g_Plain;
DMibStaticStorage inline CPlain const *g_pAnnotated = &g_Plain;
struct CApp : CActor
{
	TCFuture<int> f_Do(DMibStaticStorage CPlain const *_p) { co_await fg_Wait(); co_return _p->m_X; }
};
struct CHolder { TCFuture<int> m_Bound; };
struct CBoundHolder { NMib::NConcurrency::TCBoundActorCall<int, false> m_Bound; };
void fg_Take(TCFuture<int> &&_Bound);
TCFuture<int> fg_Kept(TCActor<CApp> _App, bool _b)
{
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	auto Braced{_App.f_Bind<&CApp::f_Do>(r)}; // W (not reported by 37a5e3e01ef3): kept by braces
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	TCFuture<int> Listed = {_App.f_Bind<&CApp::f_Do>(r)}; // C (round 357 follow-up): converted to a future in its full expression, which runs the call there
	NMib::NConcurrency::TCBoundActorCall<int, false> ListedBound = {_App.f_Bind<&CApp::f_Do>(r)}; // W: kept by a braced initializer of the bound-call type
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	CHolder Holder{_App.f_Bind<&CApp::f_Do>(r)}; // C (round 357 follow-up): converted to the future field, which runs the call there
	CBoundHolder BoundHolder{_App.f_Bind<&CApp::f_Do>(r)}; // W: kept in an aggregate's field of the bound-call type
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	auto Chosen = _b ? _App.f_Bind<&CApp::f_Do>(r) : _App.f_Bind<&CApp::f_Do>(g_pAnnotated); // W (not reported by 37a5e3e01ef3): kept through a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	Chosen = _b ? _App.f_Bind<&CApp::f_Do>(r) : _App.f_Bind<&CApp::f_Do>(g_pAnnotated); // W (not reported by 37a5e3e01ef3): assigned through a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	auto Commaed = (void(), _App.f_Bind<&CApp::f_Do>(r)); // W (not reported by 37a5e3e01ef3): kept through a comma
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	auto *pNew = new auto(_App.f_Bind<&CApp::f_Do>(r)); // W (not reported by 37a5e3e01ef3): kept by new
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	(void)pNew;
	co_return 0;
}
TCFuture<int> fg_Temporary(TCActor<CApp> _App)
{
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	co_await _App.f_Bind<&CApp::f_Do>(r); // C: awaited
	co_await fg_Move(_App.f_Bind<&CApp::f_Do>(r)); // C: awaited through a recognised move
	fg_Take(_App.f_Bind<&CApp::f_Do>(r)); // C: an argument of a call
	_App.f_Bind<&CApp::f_Do>(r); // C: a discarded value
	co_return 0;
}
TCFuture<int> fg_Prvalue(TCActor<CApp> _App)
{
	auto Bound = _App.f_Bind<&CApp::f_Do>(&g_Plain); // W (not reported by 37a5e3e01ef3): kept, given a prvalue: its temporary is gone when the call runs
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	co_await _App.f_Bind<&CApp::f_Do>(&g_Plain); // C: the same awaited in one expression
	auto ByValue = _App.f_BindByValue<&CApp::f_Do>(&g_Plain); // C: f_BindByValue kept, a copy made at the bind
	auto Annotated = _App.f_Bind<&CApp::f_Do>(g_pAnnotated); // C: kept, an lvalue naming an annotated declaration
	co_return co_await fg_Move(Bound);
}
// Kept is about the bound-call OBJECT: converted to a future in its full
// expression, the call runs there, judged where it is written.
TCFuture<int> fg_Converted(TCActor<CApp> _App)
{
	CPlain Local;
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	TCFuture<int> F = _App.f_Bind<&CApp::f_Do>(r); // C: converted to a future: the call ran there, given &g_Plain
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
	p = &Local;
	co_return co_await fg_Move(F);
}
TCFuture<int> fg_ConvertedReturn(TCActor<CApp> _App)
{
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	return _App(&CApp::f_Do, r); // C: returned from a future-returning function: converted there
}
auto fg_ReturnedBound(TCActor<CApp> _App)
{
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	return _App(&CApp::f_Do, r); // W: returned as the bound call itself, kept
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
}
