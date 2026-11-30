// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.1 as restated in §2.5.0: a coroutine's DMibStaticStorage
// parameter whose referent isn't deeply static credits nothing for list F but
// stays a source for this rule; the parameter given what isn't proven, a
// member of its referent, and a local re-pointed are reported.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CPlain { int *m_pValue = nullptr; int m_X = 0; CPlain const *m_pNext = nullptr; };
DMibStaticStorage CPlain const *fg_Identity(DMibStaticStorage CPlain const *_p) { return _p; }
CPlain const *fg_Plain();
struct CHolder { DMibStaticStorage CPlain const *m_pPlain = nullptr; };
CHolder g_H;
TCFuture<int> fg_Proven(DMibStaticStorage CPlain const *_pPlain)
{
	g_H.m_pPlain = _pPlain; // C the parameter is a source
	CPlain const *pP = fg_Identity(_pPlain); // C
	co_await fg_Wait();
	co_return pP->m_X;
}
TCFuture<int> fg_Reassigned(DMibStaticStorage CPlain const *_pPlain)
{
	_pPlain = fg_Plain(); // W the parameter given what isn't proven
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_pPlain' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	g_H.m_pPlain = _pPlain; // C (what it holds is its declaration's)
	co_await fg_Wait();
	co_return 0;
}
TCFuture<int> fg_Member(DMibStaticStorage CPlain const *_pPlain)
{
	g_H.m_pPlain = _pPlain->m_pNext; // W a member of the referent isn't static storage
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_pPlain' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it he{{.*}}
	fg_Identity(_pPlain->m_pNext); // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	co_await fg_Wait();
	co_return 0;
}
TCFuture<int> fg_Local(DMibStaticStorage CPlain const *_pPlain)
{
	CPlain Local;
	CPlain const *p = _pPlain;
	p = &Local;
	g_H.m_pPlain = p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_pPlain' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it he{{.*}}
	co_await fg_Wait();
	co_return 0;
}
