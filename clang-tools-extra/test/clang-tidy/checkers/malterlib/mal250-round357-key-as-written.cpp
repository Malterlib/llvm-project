// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 357, entries-of finding 1: the key exception of the pointer form is
// decided on the TEMPLATE AS WRITTEN: an argument given for template
// parameter P is exempt only when the class template's own declaration of
// value_type / mapped_type / element_type is written as a pointer to that
// same P (`using value_type = T *`); `mapped_type = V` never exempts the
// argument given to K, whatever V is (lines marked // W must warn in one of
// the checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Connect();
struct CEntry { int m_Client = 0; bool operator < (CEntry const &) const; };
namespace NR357K
{
	template <typename t_CValue> struct TCLinkedList { t_CValue &f_InsertLast(); t_CValue *f_GetFirst(); };
	template <typename K, typename V> struct TCStdMap
	{
		using key_type = K;
		using mapped_type = V;
		K const *f_FindSmallestKey() const;
		V const *f_Find(K const &) const;
		struct CNode *mp_pRoot = nullptr;
	};
	template <class T> struct TCIdx { using value_type = T *; T *f_Front() const; T *m_pSlot = nullptr; };
}
struct CActorK : CDistributedAppActor
{
	TCFuture<int> f_Key()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CEntry const *pKey = mp_ByCopy.f_FindSmallestKey();
		co_await fg_Connect();
		co_return pKey->m_Client; // W (not reported by 37a5e3e01ef3): a key copy of a std::map-like map isn't credited
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'pKey' refers into the data of the actor and is used after a suspension, during which other calls of the actor{{.*}}
	}
	TCFuture<int> f_Idx()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Idx.f_Front();
		co_await fg_Connect();
		co_return p->m_Client; // C: value_type written as a pointer to its parameter, credited
	}
	DMibActorEntries(Destroy) NR357K::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR357K::TCStdMap<CEntry, CEntry *> mp_ByCopy; // W (not reported by 37a5e3e01ef3): mapped_type = V doesn't exempt the argument given to K
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:65: warning: 'mp_ByCopy' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its type neither points to an e{{.*}}
	DMibActorEntriesOf(mp_Pool) NR357K::TCIdx<CEntry> mp_Idx; // C: value_type = T *, the argument given to T exempt
};
