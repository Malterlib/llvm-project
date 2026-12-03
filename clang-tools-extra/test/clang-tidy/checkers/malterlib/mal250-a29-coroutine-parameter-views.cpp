// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 29: a coroutine's parameter is named in its body while its place is the frame's copy; the old engine's
// const condition is decided at the name: an annotated coroutine parameter bound to a reference to const, or its
// address made a pointer to const at once, forms a const view (both engines silent), a non-const one is reported.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CHolder { int *m_pValue; };
TCFuture<int> fg_Wait();
TCFuture<int> fg_A(DMibStaticStorage CHolder const *_pA)
{
	CHolder const *const &rpHolder = _pA;
	int *pValue = rpHolder->m_pValue;
	co_await fg_Wait();
	co_return *pValue;
}
int fg_B(DMibStaticStorage CHolder const *_pA)
{
	CHolder const *const &rpHolder = _pA;
	return *rpHolder->m_pValue;
}
TCFuture<int> fg_C(DMibStaticStorage CHolder const *_pA)
{
	CHolder const *const *pp = &_pA;
	co_return *(*pp)->m_pValue;
}
TCFuture<int> fg_D(DMibStaticStorage CHolder const *_pA, CHolder const *_pOther)
{
	CHolder const **pp = &_pA;
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:23: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
	*pp = _pOther;
	auto &r = _pA;
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:12: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:12: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
	r = _pOther;
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:6: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but what is give{{.*}}
	co_return 0;
}
