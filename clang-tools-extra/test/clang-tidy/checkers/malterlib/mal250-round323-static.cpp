// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 323, static-storage 1: of a DMibStaticStorage parameter, the
// parameter and its referent by containment are never gone, also through
// aliases; a value obtained from it by leaving containment (an alias's load,
// a helper's, a static member function's or an operator's result) is borrowed
// from where it is obtained, reported when used after a later suspension
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CHolder
{
	int m_Value = 0;
	int *m_pValue = nullptr;
	NMib::NContainer::TCVector<int> m_Vector;
	static int *fs_Get(CHolder const &_Holder);
};
int *operator * (CHolder const &_Holder);
int &fg_Front(NMib::NContainer::TCVector<int> const &_Vector);
int *fg_GetPointer(CHolder const *_pHolder);
void fg_Record(CHolder const *_pHolder);
struct CCount { int m_Count = 0; };
struct CDerived { int const *m_pValue = nullptr; };
CCount fg_Count(CHolder const *_pHolder);
CDerived fg_Derive(CHolder const *_pHolder);
int const *fg_Find(CHolder const *_pHolder);

TCFuture<int> fg_PointerAlias(DMibStaticStorage CHolder const *_pHolder) // W a local alias of the referent
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: TCFuture coroutine 'fg_PointerAlias' uses '_pHolder' after a{{.*}}
{
	CHolder const *pHolder = _pHolder;
	int *p = pHolder->m_pValue;
	co_await fg_Wait();
	co_return *p;
}
TCFuture<int> fg_ReferenceAlias(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: TCFuture coroutine 'fg_ReferenceAlias' uses '_pHolder' after{{.*}}
{
	CHolder const &Holder = *_pHolder;
	int *p = Holder.m_pValue;
	co_await fg_Wait();
	co_return *p;
}
TCFuture<int> fg_FreeFunction(DMibStaticStorage CHolder const *_pHolder) // W a helper given a part
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: TCFuture coroutine 'fg_FreeFunction' uses '_pHolder' after a{{.*}}
{
	int &r = fg_Front(_pHolder->m_Vector);
	co_await fg_Wait();
	co_return r;
}
TCFuture<int> fg_Getter(DMibStaticStorage CHolder const *_pHolder) // W a helper given the referent
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_Getter' uses '_pHolder' after a suspe{{.*}}
{
	int *p = fg_GetPointer(_pHolder);
	co_await fg_Wait();
	co_return *p;
}
TCFuture<int> fg_StaticMember(DMibStaticStorage CHolder const &_Holder) // W a static member function given it
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: TCFuture coroutine 'fg_StaticMember' uses '_Holder' after a {{.*}}
{
	int *p = CHolder::fs_Get(_Holder);
	co_await fg_Wait();
	co_return *p;
}
TCFuture<int> fg_Operator(DMibStaticStorage CHolder const &_Holder) // W an operator given it
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: TCFuture coroutine 'fg_Operator' uses '_Holder' after a susp{{.*}}
{
	int *p = *_Holder;
	co_await fg_Wait();
	co_return *p;
}
TCFuture<int> fg_Contained(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static) read, by containment, or only handed on
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: TCFuture coroutine 'fg_Contained' uses '_pHolder' after a su{{.*}}
{
	co_await fg_Wait();
	fg_Record(_pHolder);
	co_return _pHolder->m_Value + (_pHolder->m_pValue != nullptr ? 1 : 0);
}
TCFuture<int> fg_Values(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static) given to what gives back nothing that can refer, or only tested
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_Values' uses '_pHolder' after a suspe{{.*}}
{
	co_await fg_Wait();
	if (fg_Find(_pHolder))
		co_return 0;
	co_return fg_Count(_pHolder).m_Count;
}
TCFuture<int> fg_DerivedAfter(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static) what a helper gives can refer, but is obtained after the suspension
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: TCFuture coroutine 'fg_DerivedAfter' uses '_pHolder' after a{{.*}}
{
	co_await fg_Wait();
	CDerived Derived = fg_Derive(_pHolder);
	co_return *Derived.m_pValue;
}
