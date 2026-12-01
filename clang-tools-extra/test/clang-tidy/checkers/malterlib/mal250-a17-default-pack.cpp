// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.0.4: a bound call given to a member function of another
// bound call is kept by what holds it after the call: the object only when
// the object is kept itself, the result when that is kept (a pack awaited in
// the same full expression keeps nothing; a pack kept in a variable keeps
// both, by reference).
#include "malterlib-bound-call-composition.h"
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CPlain { int m_X = 0; };
inline CPlain g_Plain;
DMibStaticStorage inline char const *g_pStatic = "Static";
void fg_Reset(char const *&_rpName = g_pStatic);
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given h{{.*}}
void fg_ResetGiven() { fg_Reset(g_pStatic); } // W the slot given to what can change it
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given h{{.*}}
void fg_Take(DMibStaticStorage char const *_p = (char const *)&g_Plain); // W at the default
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void fg_TakeDefault() { fg_Take(); } // C reported where written
struct CApp : CActor { TCFuture<int> f_Do(DMibStaticStorage CPlain const *_p) { co_await fg_Wait(); co_return 0; } };
TCFuture<int> fg_PackKept(TCActor<CApp> App)
{
	CPlain Local;
	CPlain const *r = &g_Plain;
	auto Pack = App(&CApp::f_Do, &g_Plain) + App(&CApp::f_Do, r); // W kept in the pack by reference
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	r = &Local;
	co_await fg_Move(Pack);
	co_return 0;
}
TCFuture<int> fg_PackAwaited(TCActor<CApp> App)
{
	CPlain Local;
	co_await (App(&CApp::f_Do, &g_Plain) + App(&CApp::f_Do, &Local)); // W the argument itself
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	co_return 0;
}
