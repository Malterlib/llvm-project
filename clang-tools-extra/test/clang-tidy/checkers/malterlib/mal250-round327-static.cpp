// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 327, static-storage finding 1: a class template specialization is
// deeply static only when each template type argument is, packs expanded,
// however the class stores them; the same in the "can't refer" test of a
// by-value virtual result (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
// Keeps its value in bytes, as a variant or an optional does.
template <typename ...tp_CTypes> struct TCVariantLike { alignas(8) unsigned char m_Storage[16]; int m_iType = 0; };
template <typename t_CType> struct TCOptionalLike { alignas(8) unsigned char m_Storage[16]; bool m_bValue = false; };
struct COwning { NMib::NContainer::TCVector<int> m_Values; };
struct CPlain { int m_Value = 0; };
struct CPack { TCVariantLike<int const *, int> m_Value; };
struct CNested { TCOptionalLike<TCOptionalLike<COwning>> m_Value; };
struct CFine { TCVariantLike<int, CPlain> m_Value; TCOptionalLike<CPlain> m_Optional; };
TCFuture<int> fg_Pack(DMibStaticStorage CPack const *_pPack) // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: TCFuture coroutine 'fg_Pack' uses '_pPack' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: note: {{.*}}'m_Value' of 'CPack' is given a pointer or reference as a template argument
{
	co_await fg_Wait();
	co_return _pPack->m_Value.m_iType;
}
TCFuture<int> fg_Nested(DMibStaticStorage CNested const *_pNested) // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_Nested' uses '_pNested' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: note: {{.*}}'m_Value' of 'CNested' is given a template argument that isn't deeply static
{
	co_await fg_Wait();
	co_return _pNested->m_Value.m_bValue;
}
TCFuture<int> fg_Fine(DMibStaticStorage CFine const *_pFine) // C
{
	co_await fg_Wait();
	co_return _pFine->m_Value.m_iType;
}
// Of a by-value virtual result too.
struct CResult { TCVariantLike<int const *> m_Value; };
struct CResultFine { TCOptionalLike<COwning> m_Value; };
struct ICResult { virtual CResult f_Describe() const = 0; };
struct ICResultFine { virtual CResultFine f_Describe() const = 0; };
TCFuture<int> fg_Result(DMibStaticStorage ICResult const *_pSource) // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: TCFuture coroutine 'fg_Result' uses '_pSource' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: note: {{.*}}'f_Describe' of 'ICResult' is virtual and gives a value that can refer to what isn't static
{
	co_await fg_Wait();
	(void)_pSource->f_Describe();
	co_return 0;
}
TCFuture<int> fg_ResultFine(DMibStaticStorage ICResultFine const *_pSource) // C an owner in a by-value result is fine
{
	co_await fg_Wait();
	(void)_pSource->f_Describe();
	co_return 0;
}
// An owner's traits aren't its elements: a string whose traits hold its data
// pointer is fine in a by-value result.
namespace NR327
{
	struct CStrTraits_CStrTest { void *m_pData = nullptr; };
	template <typename t_CTraits> struct TCStr { t_CTraits m_Implementation; };
}
struct CNamed { NR327::TCStr<NR327::CStrTraits_CStrTest> m_Name; };
struct ICNamed { virtual CNamed f_Describe() const = 0; };
TCFuture<int> fg_Named(DMibStaticStorage ICNamed const *_pSource) // C
{
	co_await fg_Wait();
	(void)_pSource->f_Describe();
	co_return 0;
}
