// RUN: %check_clang_tidy -check-suffixes=STORE -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=STORE -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=CALLEE -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -DCALLEE_UNIT
// RUN: %check_clang_tidy -check-suffixes=CALLEE -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs -DCALLEE_UNIT

// A holder of a DMibActorEntries collection given by a non-const reference to a function without a body in the unit
// (audit-phase-1 H03, a stated limit): two units of one program. The unit that calls a free function given the holder
// can't see the removal; the unit that defines the callee names the annotated member through its parameter and reports
// the removal there, whatever object the holder is part of. A member function of a holder is a change at the call.

#include "malterlib-actor-phase.h"

namespace NHolderBodiless
{
	using CMap = NMib::NContainer::TCMap<int, int>;
	struct CHolder { DMibActorEntries(Destroy) CMap m_Items; };
	void fg_ClearHolder(CHolder &_Holder);
	struct CHolderOwner { CHolder m_Holder; void f_Reset(); };

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		CHolder mp_Holder;
		CHolderOwner mp_Owner;
#ifndef CALLEE_UNIT
		void f_Normal()
		{
			fg_ClearHolder(mp_Holder); // the removal is in the callee's unit
			mp_Owner.f_Reset(); // W: a non-const member function of a holder without a body is a change at the call
// CHECK-MESSAGES-STORE: :[[@LINE-1]]:4: warning: 'm_Items' is declared to lose entries only in Destroy{{.*}}
			mp_Holder = CHolder{}; // W: the holder assigned, a removal here
// CHECK-MESSAGES-STORE: :[[@LINE-1]]:4: warning: 'm_Items' is declared to lose entries only in Destroy{{.*}}
		}
#endif
	};

#ifdef CALLEE_UNIT
	void fg_ClearHolder(CHolder &_Holder)
	{
		_Holder.m_Items.f_Clear(); // W: reported in this unit
// CHECK-MESSAGES-CALLEE: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy{{.*}}
	}
	void CHolderOwner::f_Reset()
	{
		m_Holder.m_Items.f_Clear(); // W
// CHECK-MESSAGES-CALLEE: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy{{.*}}
	}
#endif
}
