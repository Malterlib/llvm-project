// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 353, entries-of findings 1 and 2: "plain data" and "holds by
// containment" are ONE walk over a type (walkContained): by-value members,
// bases, array elements, the elements of declared owners at any depth, and
// template type arguments (a class may keep a `T` in bytes). It runs on the
// argument's OWN type, before any conversion to a base, and on the
// parameter's, in list B and in the entries credit alike (lines marked // W
// must warn in one of the checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
struct CKey { int m_Id = 0; };
struct CHolderKey : CKey { CEntry m_Entry; };
struct CHolderOnly { CEntry m_Entry; };
template <typename T> struct TCOpt
{
	T const *f_Get() const { return reinterpret_cast<T const *>(m_Storage); }
	alignas(T) char m_Storage[sizeof(T)];
};
template <typename T> struct TCPtrs
{
	using value_type = T;
	T f_Find(CKey const &_Key) const;
	T f_FindHolder(CHolderOnly const &_Key) const;
	T f_FindOpt(TCOpt<CEntry> const &_Key) const;
	T f_FindOptInt(TCOpt<int> const &_Key) const;
	T f_FindName(NMib::NStr::CStr const &_Key) const;
	T f_FindNumber(int const &_Key) const;
};
struct CApp : CPhaseActor
{
	void f_Test()
	{
		CHolderKey Derived;
		m_pCurrent = mp_Index.f_Find(Derived); // W (not reported by 3fa7def7828b): the argument's own type holds an entry
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here {{.*}}
		CHolderOnly Holder;
		m_pCurrent = mp_Index.f_FindHolder(Holder); // W: the parameter's type holds an entry
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here {{.*}}
		CKey Key;
		m_pCurrent = mp_Index.f_Find(Key); // C: a key
		TCOpt<CEntry> Opt;
		m_pCurrent = mp_Index.f_FindOpt(Opt); // W (not reported by 3fa7def7828b): an optional-like wrapper of an entry
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here {{.*}}
		TCOpt<int> OptInt;
		m_pCurrent = mp_Index.f_FindOptInt(OptInt); // C: an optional-like wrapper of a number
		NMib::NStr::CStr Name;
		m_pCurrent = mp_Index.f_FindName(Name); // C: a string key
		m_pCurrent = mp_Index.f_FindNumber(5); // C: a number
	}
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCPtrs<CEntry *> mp_Index;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
struct CGuarded : CDistributedAppActor
{
	TCFuture<int> f_Derived()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_Find(CHolderKey{});
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 3fa7def7828b): the argument's own type holds an entry, under the Destroy guard
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Holder()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_FindHolder(CHolderOnly{});
		co_await fg_Suspend();
		co_return p->m_Value; // W: the parameter's type holds an entry
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Opt()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_FindOpt(TCOpt<CEntry>{});
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by 3fa7def7828b): an optional-like wrapper of an entry
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Key()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_Find(CKey{});
		co_await fg_Suspend();
		co_return p->m_Value; // C: a key
	}
	TCFuture<int> f_OptInt()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_FindOptInt(TCOpt<int>{});
		co_await fg_Suspend();
		co_return p->m_Value; // C: an optional-like wrapper of a number
	}
	TCFuture<int> f_Name()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		NMib::NStr::CStr Name;
		CEntry *p = mp_Index.f_FindName(Name);
		co_await fg_Suspend();
		co_return p->m_Value; // C: a string key
	}
	TCFuture<int> f_Number()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_FindNumber(5);
		co_await fg_Suspend();
		co_return p->m_Value; // C: a number
	}
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCPtrs<CEntry *> mp_Index;
};
