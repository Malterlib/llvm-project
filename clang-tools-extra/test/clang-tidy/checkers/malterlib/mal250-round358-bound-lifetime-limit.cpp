// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 358, static-storage finding 1, a STATED LIMIT: the LIFETIME of what
// a kept by-reference bound call refers to is not verified by these
// annotations. A kept bound call that outlives an automatic variable it was
// given (annotated or not) dangles; the annotation vouches for the value
// only. Both shapes are clean here by that limit (lines marked // C must
// stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CPlain { int m_X = 0; };
inline CPlain g_Plain;
struct CApp : CActor
{
	TCFuture<int> f_Do(DMibStaticStorage CPlain const *_p) { co_await fg_Wait(); co_return _p->m_X; }
};
// The limit: the annotated local is gone when the returned bound call runs.
auto fg_ReturnedLocal(TCActor<CApp> _App) { DMibStaticStorage CPlain const *pLocal = &g_Plain; return _App(&CApp::f_Do, pLocal); } // C: the limit, an annotated local outlived
// The limit: the annotated parameter is gone when the returned bound call runs.
auto fg_ReturnedParameter(TCActor<CApp> _App, DMibStaticStorage CPlain const *_p) { return _App.f_Bind<&CApp::f_Do>(_p); } // C: the limit, an annotated parameter outlived
// Control: what isn't static given where the call is written.
void fg_Take(DMibStaticStorage CPlain const *_p);
void fg_Control() { CPlain Local; fg_Take(&Local); } // W: control
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
