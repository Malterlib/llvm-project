// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PARAM -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 336, static-storage finding 1: the shared routine hands back the
// use of the name a local reference stands for, and the credit asks the
// annotation of that use (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CDescription { int m_QueryID; char const *m_pSql; };
static constexpr CDescription gc_A{1, "A"};
struct CTest : CActor
{
	TCFuture<int> f_ViaRef()
	{
		CDescription const *p DMibStaticStorage = &gc_A;
		co_return co_await [this, p]() mutable -> TCFuture<int>
			{
				p = &mp_Entries[0];
				auto const &r = p;
				CDescription const *pUse = r;
				co_await fg_Suspend();
				co_return pUse->m_QueryID; // W (not reported by 2548c50cbdb0) the lambda's own copy, read through a local reference
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:15: warning: 'pUse' refers into the data of the actor and is used after a suspension, during which othe{{.*}}
			}();
	}
	TCFuture<int> f_Direct()
	{
		CDescription const *p DMibStaticStorage = &gc_A;
		co_return co_await [this, p]() mutable -> TCFuture<int>
			{
				p = &mp_Entries[0];
				CDescription const *pUse = p;
				co_await fg_Suspend();
				co_return pUse->m_QueryID; // W
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:15: warning: 'pUse' refers into the data of the actor and is used after a suspension, during which othe{{.*}}
			}();
	}
	TCFuture<int> f_PlainLocal()
	{
		CDescription const *p = &gc_A;
		p = &mp_Entries[0];
		auto const &r = p;
		CDescription const *pUse = r;
		co_await fg_Suspend();
		co_return pUse->m_QueryID; // W
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'pUse' refers into the data of the actor and is used after a suspension, during which othe{{.*}}
	}
	TCMap<int, CDescription> mp_Entries;
};
// By reading: a coroutine parameter whose referent isn't deeply static is
// unannotated for every credit, also read through a local reference.
struct CPlainHolder { int m_Value = 0; int *m_pOther = nullptr; };
struct CTest2 : CActor
{
	TCFuture<int> f_Param(DMibStaticStorage CPlainHolder const *_pHolder)
// CHECK-MESSAGES-PARAM: :[[@LINE-1]]:62: warning: TCFuture coroutine 'f_Param' is a member function of actor 'CTest2' and takes 'const CPlai{{.*}}
	{
		auto const &r = _pHolder;
		CPlainHolder const *pUse = r;
		co_await fg_Suspend();
		co_return pUse->m_Value;
	}
};
