// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 56 item 2: DMibActorEntries is only for a member whose class is a container the options file lists (a
// class of NodeStableContainers, or a buffer owner of OwnerTypes), the class itself: not a class derived from one, not a
// user's collection class. Elsewhere it is a misuse at the declaration that credits nothing, and so is a Member of such
// a class named by DMibActorEntryCleared or DMibActorEntriesOf (one message). A holder (a struct that contains annotated
// members) stays one: its members are checked where they are named. Lines marked // W must warn, // C must stay clean.

#include "malterlib-actor-phase.h"

namespace NUnlisted
{
	struct CEntry { int m_V = 0; };
	using CMap = TCMap<CStr, CEntry>;

	// A user's collection class: its functions would need proving.
	struct CColl
	{
		CMap m_Map;
		void f_Prune() { m_Map.f_Clear(); }
	};
	// Classes derived from listed containers.
	struct CMyMap : TCMap<CStr, CEntry> { void f_Expire() { f_Clear(); } };
	struct CMyVec : TCVector<CEntry> { void f_Grow() { this->f_Insert(CEntry{}); } };
	using CCollAlias = CColl;

	// A holder: its annotated member is a listed container.
	struct CHolder
	{
		DMibActorEntries(Destroy) CMap m_Items;
		void f_Drop() { m_Items.f_Clear(); } // W: a removal named in the holder's own function
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	};

	template <typename t_CCollection>
	struct TCApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) t_CCollection mp_Generic; // W once, for the instantiations with CColl
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_Generic' is declared DMibActorEntries, but its type, 'NUnl{{.*}}
	};

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) CColl mp_Coll; // W: a user's collection
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'mp_Coll' is declared DMibActorEntries, but its type, 'CColl',{{.*}}
		DMibActorEntries(Destroy) CMyMap mp_MyMap; // W: derived from a listed container
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_MyMap' is declared DMibActorEntries, but its type, 'CMyMap{{.*}}
		DMibActorEntries(Destroy) CMyVec mp_MyVec; // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_MyVec' is declared DMibActorEntries, but its type, 'CMyVec{{.*}}
		DMibActorEntries(Destroy) CCollAlias mp_Alias; // W: an alias of a user's collection
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_Alias' is declared DMibActorEntries, but its type, 'CCollA{{.*}}
		DMibActorEntries(Destroy) CMap mp_Map; // C: an alias of a listed container
		DMibActorEntries(Destroy) CMap mp_Maps[2]; // C: an array of them
		DMibActorEntries(Destroy) CMap &mr_Map = mp_Map; // C: a reference to one
		DMibActorEntries(Destroy) CColl *mp_pColl = nullptr; // W: a pointer to a user's collection
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_pColl' is declared DMibActorEntries, but its type, 'CColl {{.*}}
		DMibActorEntriesOf(mp_Coll) CEntry *mp_pEntry = nullptr; // W: of a Member of a user's collection
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_pEntry' is declared DMibActorEntriesOf(mp_Coll), but the t{{.*}}
		CHolder mp_Holder;

		void f_Coll() { mp_Coll.f_Prune(); } // C: the misuse credits nothing, its calls aren't judged
		void f_MyMap() { mp_MyMap.f_Clear(); mp_MyMap.f_Expire(); } // C: as above
		void f_MyVec() { mp_MyVec.f_Insert(CEntry{}); mp_MyVec.f_Grow(); } // C: as above
		void f_Map() { mp_Map.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_Maps() { mp_Maps[1].f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Maps' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_Holder() { mp_Holder.m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_HolderCall() { mp_Holder.f_Drop(); } // C: a call of a holder's function is no use of its members
	};

	struct CCleared
	{
		CCleared() = default;
		CCleared(CCleared const &) = delete;
		CCleared &operator=(CCleared const &) = delete;
		CColl m_Coll;
		DMibActorEntryCleared(m_Coll) CEntry *m_pCur = nullptr; // W: of a Member of a user's collection
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_pCur' is declared DMibActorEntryCleared(m_Coll), but the ty{{.*}}
		CMap m_Listen;
		DMibActorEntryCleared(m_Listen) CEntry *m_pPrimary = nullptr; // C
	};

	TCApp<CColl> g_First;
	TCApp<CColl> const *g_pSecond = nullptr;
	TCApp<CMap> g_Listed; // C
}
