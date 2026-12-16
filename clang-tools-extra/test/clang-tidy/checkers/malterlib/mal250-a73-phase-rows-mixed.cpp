// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// malterlib-actor-phase on removals reached in several ways: directly, through a step by a constant zero, through an
// array of pointers, through a view a constructor kept in a union member (refused), a pointer member of the same
// phases (followed), and the pointers declared DMibActorEntryCleared verified at a removal through a getter's const
// view cast back and at a move. Lines marked // W must warn, // C must stay clean.

#include "malterlib-actor-phase.h"

namespace NA73Mixed
{
	struct CEntry
	{
		int m_Value = 0;
	};

	struct CApp;
	struct CRefUnion
	{
		union
		{
			TCMap<CStr, CEntry> const *m_p;
			void const *m_pAny;
		};
		CRefUnion(CApp const &_App);
	};

	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCMap<CStr, CEntry> mp_Map;
		DMibActorEntries(Destroy) TCMap<CStr, CEntry> *mp_pFollowed = nullptr;

		// A removal on the member itself.
		void f_Direct() { mp_Map.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_Direct'{{.*}}

		// A step by a constant zero is the same object.
		void f_ZeroStep() { auto *pMap = &mp_Map + 0; (*pMap).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}

		// Cleared through an array of pointers to it: reported where it is cleared through the element.
		void f_ArrayElement()
		{
			decltype(&mp_Map) aMaps[] = {&mp_Map}; // C (the array's element is followed)
			(*aMaps[0]).f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_ArrayElement'{{.*}}
		}

		// Refused: a view of the member kept by a constructor in a union member, outside the cells.
		void f_UnionKept() { CRefUnion Ref(*this); const_cast<TCMap<CStr, CEntry> *>(Ref.m_p)->f_Clear(); } // W (not analysed)
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'f_UnionKept' is not analysed by the malterlib checks because it uses an object made or set by code that keeps a view {{.*}} (DMibActorEntries){{.*}}

		// A pointer member declared DMibActorEntries with the same phases kept in a function that isn't of its
		// phases: followed there, where it names its referent.
		void f_PointerKept() { mp_pFollowed = &mp_Map; } // C
	};

	CRefUnion::CRefUnion(CApp const &_App) : m_p(&_App.mp_Map) {}
}

// The pointers declared DMibActorEntryCleared, verified at the removals.
namespace NA73MixedCleared
{
	template <typename t_CType>
	struct TCUniquePointer
	{
		t_CType *m_p = nullptr;
		t_CType &operator*() const;
		t_CType *operator->() const;
	};
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		t_CValue *f_FindEqual(t_CKey const &_Key);
		bool f_Remove(t_CKey const &_Key);
		void f_Clear();
		TCMap();
		TCMap(TCMap &&);
		~TCMap();
	};
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
	struct CEntry
	{
		int m_Value = 0;
	};
	struct CInternal : NMib::NConcurrency::CActorInternal
	{
		CInternal() = default;
		CInternal(CInternal const &) = delete;
		CInternal &operator=(CInternal const &) = delete;
		TCMap<int, CEntry> m_Map;
		DMibActorEntryCleared(m_Map) CEntry *m_pPrimary = nullptr;
	};
	struct CApp : NMib::NConcurrency::CActor
	{
		TCUniquePointer<CInternal> mp_pInternal;

		// A removal through a getter's const view cast back, not cleared.
		TCMap<int, CEntry> const &f_Get() const { return mp_pInternal->m_Map; }
		void f_CastBack() { const_cast<TCMap<int, CEntry> &>(f_Get()).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Map' loses an entry here in 'f_CastBack', but 'm_pPrimary'{{.*}}

		// The removal is at the move and the clearing in its synchronous step: clean.
		void f_MovedCleared() { auto &I = *mp_pInternal; auto Taken = fg_Move(I.m_Map); I.m_pPrimary = nullptr; } // C

		// Moved, not cleared: one report.
		void f_Moved() { auto &I = *mp_pInternal; auto Taken = fg_Move(I.m_Map); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_Map' loses an entry here in 'f_Moved', but 'm_pPrimary'{{.*}}

		// Cleared before the move: clean.
		void f_Before() { auto &I = *mp_pInternal; I.m_pPrimary = nullptr; auto Taken = fg_Move(I.m_Map); } // C
	};
}
