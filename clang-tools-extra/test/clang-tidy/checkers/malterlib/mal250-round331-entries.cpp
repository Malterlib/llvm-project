// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 331, entries-of findings 1-4 (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_Link; };
inline CEntry g_Foreign;
namespace NR331
{
	template <typename T> struct TCPool { T *f_GetFirst() { return fg_ModelResult<T *>(*this); } T *&f_Cursor() { return fg_ModelResult<T *&>(*this); } T *f_Get() { return fg_ModelResult<T *>(*this); } };
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		void f_InsertLast(T *_p);
		template <typename K> T *f_Find(K const &_Key);
		template <typename K> T *f_Find(K const &_Key) const;
	};
}
template <typename T> struct TCPair { using value_type = T *; T *m_pFirst; T *m_pSecond; };
template <typename T> struct TCPairDefault { using value_type = T *; T *m_pFirst = nullptr; T *m_pSecond = nullptr; };
inline auto g_Lambda = [] {};
struct CWrappedClosure { decltype(g_Lambda) m_fClosure; };
struct CPlainKey { int m_Key = 0; };
struct CState : CPhaseActor
{
	// 1: a `T *&` accessor of Member itself gives a slot, not an entry.
	void f_Cursor()
	{
		mp_pCurrent = mp_Pool.f_Cursor(); // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_Cursor' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
// CHECK-MESSAGES: :[[@LINE-2]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one{{.*}}
		mp_pCurrent = mp_Pool.f_Get(); // C
	}
	// 2: a co_return of a slot of a future that gives a reference is a return of it.
	TCFuture<CEntry *&> f_SlotFuture()
	{
		co_return mp_pCurrent; // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or {{.*}}
	}
	TCFuture<CEntry *> f_ValueFuture()
	{
		co_await fg_Suspend();
		co_return mp_pCurrent; // C a copy
	}
	// 3: a key holds no callable anywhere.
	void f_Keys()
	{
		mp_Free.f_InsertLast(mp_Free.f_Find(CWrappedClosure{g_Lambda})); // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'mp_Free' is declared to hold entries of 'mp_Pool'{{.*}}
		mp_Free.f_InsertLast(mp_Free.f_Find(CPlainKey{})); // C
	}
	// 4: a brace construction of an aggregate collection, like the constructor form.
	void f_Braces()
	{
		mp_Pair = {mp_Pool.f_GetFirst(), nullptr}; // C (reported by 71f421aa469d)
		mp_PairDefault = {}; // C (reported by 71f421aa469d)
		mp_PairDefault = TCPairDefault<CEntry>{}; // C (reported by 71f421aa469d)
		mp_Pair = {&g_Foreign, nullptr}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Pair' is declared to hold entries of 'mp_Pool'{{.*}}
	}
	DMibActorEntries(Destroy) NR331::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCurrent = nullptr;
	DMibActorEntriesOf(mp_Pool) NR331::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) TCPair<CEntry> mp_Pair{mp_Pool.f_GetFirst(), nullptr}; // C (reported by 71f421aa469d)
	DMibActorEntriesOf(mp_Pool) TCPairDefault<CEntry> mp_PairDefault{}; // C (reported by 71f421aa469d)
};
