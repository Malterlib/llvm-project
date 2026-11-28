// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 323, static-storage 1 by the shared flow: of a DMibStaticStorage
// parameter, a value obtained by leaving containment is borrowed from where it
// is obtained; reported when used after a suspension that came after that
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CDerived { int const *m_pValue = nullptr; };
struct CHolder
{
	int m_Value = 0;
	int *m_pValue = nullptr;
	int &m_rValue;
	NMib::NContainer::TCVector<int> m_Vector;
};
int &fg_Front(NMib::NContainer::TCVector<int> const &_Vector);
CDerived fg_Derive(CHolder const *_pHolder);
void fg_Use(int _Value);

// Accepted: obtained after the suspension.
TCFuture<int> fg_ResultAfter(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static)
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: TCFuture coroutine 'fg_ResultAfter' uses '_pHolder' after a {{.*}}
{
	co_await fg_Wait();
	CDerived Result = fg_Derive(_pHolder);
	co_return *Result.m_pValue;
}
TCFuture<int> fg_LoadAfter(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static)
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: TCFuture coroutine 'fg_LoadAfter' uses '_pHolder' after a su{{.*}}
{
	co_await fg_Wait();
	fg_Use(*_pHolder->m_pValue);
	co_return fg_Front(_pHolder->m_Vector);
}
// Accepted: obtained before the first suspension and not used after it.
TCFuture<int> fg_NotUsedAfter(DMibStaticStorage CHolder const *_pHolder) // C
{
	int *p = _pHolder->m_pValue;
	fg_Use(*p);
	co_await fg_Wait();
	co_return 0;
}
// Accepted: an alias of the referent, or of a part of it by containment, is
// the referent, whenever it is made; a load from it after the suspension.
TCFuture<int> fg_AliasLoadAfter(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static)
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: TCFuture coroutine 'fg_AliasLoadAfter' uses '_pHolder' after{{.*}}
{
	CHolder const &Holder = *_pHolder;
	CHolder const *pHolder = _pHolder;
	int *const &rpValue = _pHolder->m_pValue;
	co_await fg_Wait();
	co_return *Holder.m_pValue + *pHolder->m_pValue + *rpValue + Holder.m_Value;
}

// Reported: obtained before a suspension, used after it.
TCFuture<int> fg_PointerBefore(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: TCFuture coroutine 'fg_PointerBefore' uses '_pHolder' after {{.*}}
{
	auto *p = _pHolder->m_pValue;
	co_await fg_Wait();
	co_return *p;
}
TCFuture<int> fg_EntryBefore(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: TCFuture coroutine 'fg_EntryBefore' uses '_pHolder' after a {{.*}}
{
	auto &r = fg_Front(_pHolder->m_Vector);
	co_await fg_Wait();
	co_return r;
}
TCFuture<int> fg_ResultBefore(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: TCFuture coroutine 'fg_ResultBefore' uses '_pHolder' after a{{.*}}
{
	CDerived Result = fg_Derive(_pHolder);
	co_await fg_Wait();
	co_return *Result.m_pValue;
}
TCFuture<int> fg_ReferenceMemberBefore(DMibStaticStorage CHolder const &_Holder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: TCFuture coroutine 'fg_ReferenceMemberBefore' uses '_Holder'{{.*}}
{
	int const &r = _Holder.m_rValue;
	co_await fg_Wait();
	co_return r;
}
TCFuture<int> fg_AliasLoadBefore(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: TCFuture coroutine 'fg_AliasLoadBefore' uses '_pHolder' afte{{.*}}
{
	CHolder const &Holder = *_pHolder;
	int *p = Holder.m_pValue;
	co_await fg_Wait();
	co_return *p;
}
TCFuture<int> fg_Binding(DMibStaticStorage CHolder const *_pHolder) // C (round 325: F, the type rule, as not annotated when not deeply static)
{
	auto [pValue] = fg_Derive(_pHolder);
	co_await fg_Wait();
	co_return *pValue;
}
TCFuture<int> fg_Capture(DMibStaticStorage CHolder const *_pHolder) // C (round 325: F, the type rule, as not annotated when not deeply static)
{
	auto fGet = [p = _pHolder->m_pValue] { return *p; };
	co_await fg_Wait();
	co_return fGet();
}
// Reported: obtained after one suspension, used after a later one.
TCFuture<int> fg_BetweenSuspensions(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: TCFuture coroutine 'fg_BetweenSuspensions' uses '_pHolder' a{{.*}}
{
	co_await fg_Wait();
	int *p = _pHolder->m_pValue;
	co_await fg_Wait();
	co_return *p;
}
