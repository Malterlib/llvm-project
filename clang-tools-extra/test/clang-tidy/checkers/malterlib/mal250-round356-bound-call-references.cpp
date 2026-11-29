// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 356, static-storage finding 1: an actor call written `App(&C::f,
// args...)` and `f_Bind<&C::f>(args...)` hold REFERENCES to their arguments
// and give them to the target when the bound call RUNS (Malterlib's
// TCBoundActorCall with t_bByValue false). An argument is judged where the
// call is written only when the bound call is a temporary of its full
// expression; KEPT (a variable, a member, a capture, returned), it is proven
// only by an lvalue naming an annotated declaration (round 357: a prvalue
// proves nothing, its temporary is gone when the call runs); never a
// tracked local's current value, also not through a const reference to it. f_BindByValue
// copies at the bind (t_bByValue true, TCDecay'd parameters) and is judged
// where written. For every verified parameter annotation (lines marked // W
// must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CPlain { int m_X = 0; };
inline CPlain g_Plain;
DMibStaticStorage inline CPlain const *g_pAnnotated = &g_Plain;
struct CEntry { int m_Value = 0; };
namespace NR356B { template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); }; }
struct CApp : CActor
{
	TCFuture<int> f_Do(DMibStaticStorage CPlain const *_p) { co_await fg_Wait(); co_return _p->m_X; }
	TCFuture<int> f_Take(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry) { co_await fg_Wait(); co_return _pEntry ? 1 : 0; }
	DMibActorEntries(Destroy) NR356B::TCPool<CEntry> mp_Pool;
};
TCFuture<int> fg_Bind(TCActor<CApp> _App)
{
	CPlain Local;
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	auto Bound = _App.f_Bind<&CApp::f_Do>(r); // W (not reported by 7621b778fe18): kept, given a tracked local's current value through a const reference
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	p = &Local;
	co_return co_await fg_Move(Bound);
}
TCFuture<int> fg_Call(TCActor<CApp> _App)
{
	CPlain Local;
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	auto Bound = _App(&CApp::f_Do, r); // W (not reported by 7621b778fe18): the call-operator form, kept
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	p = &Local;
	co_return co_await fg_Move(Bound);
}
TCFuture<int> fg_Awaited(TCActor<CApp> _App)
{
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	co_return co_await _App.f_Bind<&CApp::f_Do>(r); // C: awaited in the full expression it is made in
}
TCFuture<int> fg_ByValue(TCActor<CApp> _App)
{
	CPlain Local;
	CPlain const *p = &g_Plain;
	CPlain const *const &r = p;
	auto Bound = _App.f_BindByValue<&CApp::f_Do>(r); // C: f_BindByValue kept, a copy made at the bind
	p = &Local;
	co_return co_await fg_Move(Bound);
}
TCFuture<int> fg_KeptStatic(TCActor<CApp> _App)
{
	auto Bound = _App.f_Bind<&CApp::f_Do>(&g_Plain); // W (round 357): kept, given a prvalue of a static designation, whose temporary is gone when the call runs
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	co_return co_await fg_Move(Bound);
}
TCFuture<int> fg_KeptAnnotated(TCActor<CApp> _App)
{
	auto Bound = _App.f_Bind<&CApp::f_Do>(g_pAnnotated); // C: kept, given an annotated declaration's value
	co_return co_await fg_Move(Bound);
}
struct CApp2 : CActor
{
	TCFuture<int> f_Entries(TCActor<CApp> _App, bool _bFirst)
	{
		CEntry *p = _bFirst ? nullptr : nullptr;
		auto Bound = _App.f_Bind<&CApp::f_Take>(p); // W: a DMibActorEntriesOf parameter, kept, a tracked local's value
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may{{.*}}
		co_return co_await fg_Move(Bound);
	}
	TCFuture<int> f_EntriesAwaited(TCActor<CApp> _App, bool _bFirst)
	{
		CEntry *p = _bFirst ? nullptr : nullptr;
		co_return co_await _App.f_Bind<&CApp::f_Take>(p); // W: the same, awaited: a plain local given to the forwarding reference of the binder is untracked, as before
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may{{.*}}
	}
	TCFuture<int> f_EntriesNull(TCActor<CApp> _App)
	{
		auto Bound = _App.f_Bind<&CApp::f_Take>(nullptr); // W (round 357): kept, given a prvalue null, whose temporary is gone when the call runs
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may{{.*}}
		co_return co_await fg_Move(Bound);
	}
};
