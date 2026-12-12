// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs

// Assignment 73, U1: the `union` mode of malterlib-actor-phase (DebugPhaseRows: union, the default: the second RUN line): the walk reports as without
// the phase rows, the rows run too. A finding of the rows is reported unless the walk reports the same member on the
// same source line (then the walk's text and column alone); a root only the rows refuse is reported, one the walk's
// rules refuse too is reported as by the walk alone. The pointers declared DMibActorEntryCleared are verified at the
// removals either engine finds. Each case is one where only one engine sees the event, or both on one line. Lines
// marked // W must warn, // C must stay clean.

#include "malterlib-actor-phase.h"

namespace NA73Union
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

		// Both engines report the member on this line: the walk's report alone.
		void f_Both() { mp_Map.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_Both'{{.*}}

		// Both report it on one line in other columns (a step by a constant zero is the same object): the walk's.
		void f_BothColumns() { auto *pMap = &mp_Map + 0; (*pMap).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_BothColumns'{{.*}}

		// The walk reports where the array of pointers to it is made, the rows where it is cleared through the
		// element (another line): both.
		void f_RowsOnly()
		{
			decltype(&mp_Map) aMaps[] = {&mp_Map}; // W (the walk)
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_RowsOnly'{{.*}}
			(*aMaps[0]).f_Clear(); // W (the rows)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Map' is declared to lose entries only in Destroy, but is changed here in 'f_RowsOnly'{{.*}}
		}

		// Only the rows refuse it: a view of the member kept by a constructor in a union member, outside the cells.
		void f_RowsRefused() { CRefUnion Ref(*this); const_cast<TCMap<CStr, CEntry> *>(Ref.m_p)->f_Clear(); } // W (not analysed)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'f_RowsRefused' is not analysed by the malterlib checks because it uses an object made or set by code that keeps a view {{.*}} (DMibActorEntries){{.*}}

		// Only the walk reports it: a pointer member declared DMibActorEntries kept in a function that isn't of
		// its phases (the rows: kept in a member with the same phases that names its referent is followed there).
		void f_WalkOnly() { mp_pFollowed = &mp_Map; } // W (the walk's report stays)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_pFollowed' is declared to lose entries only in Destroy, but is changed here in 'f_WalkOnly'{{.*}}
	};

	CRefUnion::CRefUnion(CApp const &_App) : m_p(&_App.mp_Map) {}
}

// The pointers declared DMibActorEntryCleared, verified at the removals either engine finds.
namespace NA73UnionCleared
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

		// A removal only the rows find (through a getter's const view cast back), not cleared.
		TCMap<int, CEntry> const &f_Get() const { return mp_pInternal->m_Map; }
		void f_RowsOnly() { const_cast<TCMap<int, CEntry> &>(f_Get()).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Map' loses an entry here in 'f_RowsOnly', but 'm_pPrimary'{{.*}}

		// A removal only the walk finds at the move's call, cleared after it (the walk's own false report, which
		// stays: the rows find the removal at the move and the clearing in its step).
		void f_WalkOnly() { auto &I = *mp_pInternal; auto Taken = fg_Move(I.m_Map); I.m_pPrimary = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_Map' loses an entry here in 'f_WalkOnly', but 'm_pPrimary'{{.*}}

		// Both find it, not cleared: one report.
		void f_Both() { auto &I = *mp_pInternal; auto Taken = fg_Move(I.m_Map); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_Map' loses an entry here in 'f_Both', but 'm_pPrimary'{{.*}}

		// Both find it, cleared before: clean.
		void f_Before() { auto &I = *mp_pInternal; I.m_pPrimary = nullptr; auto Taken = fg_Move(I.m_Map); } // C
	};
}
