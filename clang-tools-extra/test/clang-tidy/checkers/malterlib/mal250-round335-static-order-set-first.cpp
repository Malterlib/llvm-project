// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 335, static-storage finding 1: whether a coroutine parameter's
// DMibStaticStorage credits anything is a fact about the declaration, the
// same for every consumer at all times; f_Set first, the same reports as with
// the other order (no // C or // W marks: the pins are the result).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CPlain { int *m_pValue = nullptr; int m_X = 0; };
struct CHolder
{
	TCFuture<int> f_Set(DMibStaticStorage CPlain const *_pPlain, CHolder const *_pOther);
	DMibSetByOwnClass CPlain const *m_p = nullptr;
};
TCFuture<int> CHolder::f_Set(DMibStaticStorage CPlain const *_pPlain, CHolder const *_pOther)
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: TCFuture coroutine 'f_Set' uses '_pPlain' after a suspension, but it takes it as 'const CP{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: TCFuture coroutine 'f_Set' uses '_pOther' after a suspension, but it takes it as 'const CH{{.*}}
{
	m_p = _pPlain;
	CPlain const *q = _pOther->m_p;
	co_await fg_Wait();
	co_return q->m_X;
}
TCFuture<int> fg_G(CHolder const *_pHolder)
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: TCFuture coroutine 'fg_G' uses '_pHolder' after a suspension, but it takes it as 'const CH{{.*}}
{
	CPlain const *p = _pHolder->m_p;
	co_await fg_Wait();
	co_return p->m_X;
}
