// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 40, fix list 8, A-1: whether a bound actor call is kept is one predicate of the engine, shared by every
// rule with a bound-argument sink: a temporary a local reference binds is kept (its lifetime is extended), so a
// DMibStaticStorage argument is proven only by an lvalue naming an annotated declaration, as the old engine has it.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CPlain { int m_X = 0; };
inline CPlain g_Plain;
DMibStaticStorage inline CPlain const *g_pAnnotated = &g_Plain;
struct CApp : CActor
{
	TCFuture<int> f_Do(DMibStaticStorage CPlain const *_p) { co_await fg_Wait(); co_return _p->m_X; }
};
template <typename T> void fg_DetachValue(T _v);
TCFuture<int> fg_Kept(TCActor<CApp> _App)
{
	auto &&Bound = _App.f_Bind<&CApp::f_Do>(&g_Plain); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:42: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	auto const &Bound2 = _App(&CApp::f_Do, &g_Plain); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:41: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	auto &&Bound3 = _App(&CApp::f_Do, g_pAnnotated); // C (an lvalue naming an annotated declaration)
	fg_DetachValue(_App(&CApp::f_Do, &g_Plain)); // W (Assignment 91 item 1b: given by value to a free function, which can keep it)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	co_return co_await fg_Move(Bound);
}
