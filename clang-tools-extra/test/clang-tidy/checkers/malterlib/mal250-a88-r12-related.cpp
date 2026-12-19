// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 88 (the twelfth review's d05b-related.cpp, its marks: W must warn, C must stay clean; the decided verdicts of the
// coordinator's decisions on the review): every report pinned.
// run12.sh d05b-related.cpp: a holder class in the namespace of a listed container that a related class's function
// gives (section 4: the related classes "each in the container's own namespace"); its own code, before and after.
#include "malterlib-actor-phase.h"
using namespace NMib;
using namespace NMib::NConcurrency;
namespace NL3
{
	struct CEntry
	{
		int m_Value = 0;
	};
	struct CState;
	template <typename T>
	struct TCPool
	{
		struct CIterator
		{
			CState *f_State() const;
			T *operator->() const;
			void f_Next();
			void f_Remove();
		};
		CIterator f_GetIterator();
		T *f_GetFirst();
		void f_Clear();
	};
	struct CState
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> m_Items;
		void f_Early() { m_Items.f_Clear(); } // W: defined before the pool is used
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_Late();
		void f_Late2();
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
		CState mp_State;
		void f_M01() { auto It = mp_Pool.f_GetIterator(); It.f_State()->m_Items.f_Clear(); } // W: through what the iterator gives
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_M02() { mp_State.f_Late(); mp_State.f_Late2(); } // C
		void f_M03() { mp_Pool.f_GetIterator().f_State()->f_Late(); } // C
	};
	inline void CState::f_Late() { m_Items.f_Clear(); } // W: defined after the pool is used
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	inline void CState::f_Late2() { CState Copy; Copy = *this; m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
}
