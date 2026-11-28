// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 334, stable finding 1: "an actor class can't be copied, moved or
// assigned" is checked where it is assumed: a DMibSetInConstructor member
// is credited only in a class whose named actor base declares its copy
// constructor and copy assignment deleted (the test CActor does, like
// Malterlib's; the test CActorInternal doesn't); const members don't depend
// on it (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR334
{
	template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; };
	struct CActorInternal
	{
		CActorInternal() = default;
		CActorInternal(CActorInternal const &) = delete;
		CActorInternal &operator = (CActorInternal const &) = delete;
	};
}
struct CInternalCopyable : CActorInternal
{
	TCFuture<int> f_Hold()
	{
		int const *p = &m_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W (not reported by 026fb01c1dce) the object can be assigned as a whole
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after{{.*}}
	}
	TCFuture<int> f_HoldConst()
	{
		int const *p = &m_Const[0];
		co_await fg_Suspend();
		co_return *p; // C const
	}
	DMibSetInConstructor NR334::TCVector<int> m_Fixed;
	NR334::TCVector<int> const m_Const;
};
struct CInternalFixed : NR334::CActorInternal
{
	TCFuture<int> f_Hold()
	{
		int const *p = &m_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // C its base deletes copying
	}
	DMibSetInConstructor NR334::TCVector<int> m_Fixed;
};
struct CActorFixed : CActor
{
	TCFuture<int> f_Hold()
	{
		int const *p = &m_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // C
	}
	DMibSetInConstructor NR334::TCVector<int> m_Fixed;
};
