// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 347, entries-of finding 1: an annotated member, collection or
// member-function result is credited only on an object path, the notion the
// verification uses: `operator->` or `operator *` of a by-value class that
// isn't a declared owner (an optional-like wrapper) is not a path; a pimpl
// through a declared owner is (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
template <typename T> struct TCOpt
{
	T *operator -> ();
	T &operator * ();
	void f_Clear();
	alignas(T) char m_Storage[sizeof(T)];
};
struct CHolder
{
	CHolder() = default;
	CHolder(CHolder const &) = delete;
	CHolder(CHolder &&) = delete;
	CHolder &operator = (CHolder const &) = delete;
	CHolder &operator = (CHolder &&) = delete;
	DMibActorEntriesOf(mp_Pool) CEntry *f_Current() { return m_pCurrent; }
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
struct CApp : CDistributedAppActor
{
	TCFuture<int> f_Arrow()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Opt->f_Current();
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by e94503ca1f65)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_Star()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = (*mp_Opt).f_Current();
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by e94503ca1f65)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_Pimpl()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_pHolder->f_Current();
		co_await fg_Suspend();
		co_return p->m_Value; // C through a declared owner
	}
	TCFuture<int> f_Member()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Holder.f_Current();
		co_await fg_Suspend();
		co_return p->m_Value; // C a by-value member
	}
	void f_Reset() { mp_Opt.f_Clear(); }
	TCOpt<CHolder> mp_Opt;
	CHolder mp_Holder;
	NMib::NStorage::TCSharedPointer<CHolder> mp_pHolder;
};
