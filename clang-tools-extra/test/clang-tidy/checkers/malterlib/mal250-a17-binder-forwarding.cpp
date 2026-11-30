// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0 (engine audit U10): the binder on an actor call whose
// operator takes the member function by forwarding reference, as Malterlib's
// TCActor::operator () does: the argument is verified, no pointer formation.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CPlain { int m_X = 0; };
inline CPlain g_Plain;
struct CApp : CActor
{
	TCFuture<int> f_Do(DMibStaticStorage CPlain const *_p) { co_await fg_Wait(); co_return _p->m_X; }
};
TCFuture<int> fg_Good(TCActor<CApp> _App) { co_return co_await _App(&CApp::f_Do, &g_Plain); }
TCFuture<int> fg_Bad(TCActor<CApp> _App) { CPlain Local; co_return co_await _App(&CApp::f_Do, &Local); }
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
TCFuture<int> fg_Bad2(TCActor<CApp> _App, CPlain const *_pF) { co_return co_await _App(&CApp::f_Do, _pF); }
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
