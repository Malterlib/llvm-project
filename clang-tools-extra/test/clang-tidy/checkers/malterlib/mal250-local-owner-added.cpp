// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --implicit-check-not='warning:' %s

// Owner (names rule N5): a removal by a key is the function's own only when the key was made fresh for the collection
// AND an entry was ADDED with it on every way to the removal. (Stated limit L13, the coordinator's decision of
// 2026-12-14: whether the entry was removed already between is not looked at: mal250-a81-owner-gap.cpp.) What
// only gives an entry or a key adds nothing: a lookup (`f_FindEqual`, `find`), an element access, a declared
// DMibGivesEntry or DMibGivesEntryKey. An addition is a function declared DMibAddsEntry, the lists' additions and lookup
// operators (`operator []`, `operator ()`, which insert what they don't find), or one of the lists' EntryAddingMethods.
// (The reviews' e-default-construction-and-lists.cpp f_D4, reported before the integration, then accepted because the
// proof took a declared DMibGivesEntry for an addition.) `// W` reported, `// C` clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;

namespace std
{
	template <class K, class V> struct map
	{
		struct iterator { V *operator->() const; };
		V &operator [] (K const &_Key);
		iterator find(K const &_Key);
		decltype(sizeof(0)) erase(K const &_Key);
	};
}

struct CE { int m_V = 0; };

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy, Owner) NMib::NContainer::TCMap<CStr, CE> mp_OwnedMap;
	DMibActorEntries(Destroy, Owner) std::map<CStr, CE> mp_Owned;

	void f_Added() { auto K = fg_RandomID(mp_OwnedMap); mp_OwnedMap[K]; mp_OwnedMap.f_Remove(K); } // C
	void f_LookupOnly() { auto K = fg_RandomID(mp_OwnedMap); (void)mp_OwnedMap.f_FindEqual(K); mp_OwnedMap.f_Remove(K); } // W (a lookup adds nothing)
// CHECK: :[[@LINE-1]]:93: warning: 'mp_OwnedMap' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_OwnedMap); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	void f_OneBranch(bool _bAdd) { auto K = fg_RandomID(mp_OwnedMap); if (_bAdd) mp_OwnedMap[K]; mp_OwnedMap.f_Remove(K); } // W (added on one way only)
// CHECK: :[[@LINE-1]]:95: warning: 'mp_OwnedMap' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven{{.*}} (names rule N5)
	void f_Twice() { auto K = fg_RandomID(mp_OwnedMap); mp_OwnedMap[K]; mp_OwnedMap.f_Remove(K); mp_OwnedMap.f_Remove(K); } // C: L13 (the entry is gone; not looked at)
	void f_ClearedBetween() { auto K = fg_RandomID(mp_OwnedMap); mp_OwnedMap[K]; mp_OwnedMap.f_Clear(); mp_OwnedMap.f_Remove(K); } // W: f_Clear without authority; the removal C (L13)
// CHECK: :[[@LINE-1]]:79: warning: 'mp_OwnedMap' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_OtherKey() { auto K = fg_RandomID(mp_OwnedMap); auto L = fg_RandomID(mp_OwnedMap); mp_OwnedMap[L]; mp_OwnedMap.f_Remove(K); } // W (added with another fresh key)
// CHECK: :[[@LINE-1]]:108: warning: 'mp_OwnedMap' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven{{.*}} (names rule N5)
	void f_TwoKeys() { auto K = fg_RandomID(mp_OwnedMap); mp_OwnedMap[K]; auto L = fg_RandomID(mp_OwnedMap); mp_OwnedMap[L]; mp_OwnedMap.f_Remove(K); mp_OwnedMap.f_Remove(L); } // C (each its own)

	// By the lists (a class that declares nothing): a lookup operator inserts, a named lookup doesn't.
	void f_ListsSubscript() { auto K = fg_RandomID(mp_Owned); mp_Owned[K]; mp_Owned.erase(K); } // C
	void f_ListsFind() { auto K = fg_RandomID(mp_Owned); (void)mp_Owned.find(K); mp_Owned.erase(K); } // W
// CHECK: :[[@LINE-1]]:79: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'erase' here by a key that isn't proven{{.*}} (names rule N5)
};
