// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 322, static-storage findings 1 and 2: what is static is the referent
// of an annotated pointer or reference parameter and what is in it by
// containment; what is reached from it by leaving containment is ordinary
// data (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
namespace NR322 { template <typename K, typename V> struct TCMap { V *f_FindEqual(K const &); V const *f_FindEqual(K const &) const; void f_Clear(); }; }
struct CHolder
{
	int m_Value = 0;
	int *m_pValue = nullptr;
	int &m_rValue;
	NMib::NContainer::TCVector<int> m_Vector;
	NR322::TCMap<int, int> m_Map;
};
TCFuture<int> fg_MemberRef(DMibStaticStorage CHolder const &_Holder) // W a pointer held in what it refers to
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: TCFuture coroutine 'fg_MemberRef' uses '_Holder' after a sus{{.*}}
{
	int *pValue = _Holder.m_pValue;
	co_await fg_Wait();
	co_return *pValue;
}
TCFuture<int> fg_OwnRef(DMibStaticStorage CHolder const &_Holder) // W (round 325: F, the type rule, as not annotated when not deeply static) what is in it by containment
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_OwnRef' uses '_Holder' after a suspen{{.*}}
{
	int const *pValue = &_Holder.m_Value;
	co_await fg_Wait();
	co_return *pValue;
}
TCFuture<int> fg_ReferenceMember(DMibStaticStorage CHolder *_pHolder) // W what a reference member refers to
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: TCFuture coroutine 'fg_ReferenceMember' uses '_pHolder' afte{{.*}}
{
	int &rValue = _pHolder->m_rValue;
	co_await fg_Wait();
	co_return rValue;
}
TCFuture<int> fg_OwnerEntry(DMibStaticStorage CHolder *_pHolder) // W an entry of an owner in it
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: TCFuture coroutine 'fg_OwnerEntry' uses '_pHolder' after a s{{.*}}
{
	int &rValue = _pHolder->m_Vector[0];
	co_await fg_Wait();
	co_return rValue;
}
TCFuture<int> fg_MapEntry(DMibStaticStorage CHolder const &_Holder) // C (round 325: F, the type rule, as not annotated when not deeply static) what a lookup gives, obtained before the suspension (round 323)
{
	int const *pValue = _Holder.m_Map.f_FindEqual(1);
	co_await fg_Wait();
	co_return *pValue;
}
TCFuture<int> fg_OwnPointer(DMibStaticStorage CHolder *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static) what is in it by containment
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: TCFuture coroutine 'fg_OwnPointer' uses '_pHolder' after a s{{.*}}
{
	int *pValue = &_pHolder->m_Value;
	co_await fg_Wait();
	co_return *pValue;
}
