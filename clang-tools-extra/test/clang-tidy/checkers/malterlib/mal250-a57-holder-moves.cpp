// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A holder (an object that holds annotated collections or phase flags) moved out, followed as its addresses and
// placements are: what reaches a parameter
// of rvalue-reference type, by the callee's declaration and the value's own category (consumesGiven), a move
// constructor, a move assignment or any function's `&&` parameter, is moved out. So through an accessor, an owning
// pointer's `f_Get()`, a local pointer from either, an rvalue-reference local; a local holder of its own, or a copy,
// moved is not. Lines marked // W must warn, // C must stay clean.

#include "malterlib-actor-phase.h"

namespace NMib
{
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &&_Value);
}

namespace NHolderMoves
{
	using NMib::fg_Move;

	using CMap = NMib::NContainer::TCMap<int, int>;
	bool fg_Cond();
	struct CState
	{
		DMibActorEntries(Destroy) CMap m_Items;
		int m_Other = 0;
	};
	struct CFlagged
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
	};
	template <typename t_CType>
	struct TCUniquePointer
	{
		t_CType *f_Get() const;
		t_CType *operator -> () const;
		t_CType &operator * () const;
	};
	void fg_Take(CState &&_State);
	void fg_Keep(CState const &_State);
	void fg_Consume(CState &&_State) { CState Moved = fg_Move(_State); } // C: given to be moved from; the caller's binding is the move
	void fg_Steal(CState &_State) { CState Moved = fg_Move(_State); } // W: H47, a holder given by non-const reference moved out
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		CState mp_State;
		CState mp_Other;
		TCUniquePointer<CState> mp_pState;

		CState &fp_State() { return mp_State; } // C: a holder returned changeable (Assignment 67 A2; the rows, in the default union since Assignment 73) [switch R1: a holder handed on keeps its annotation]
		CState *fp_StatePtr() { return &mp_State; } // C: the same [switch R1: a holder handed on keeps its annotation]

		void f_Accessor() { CState Moved = fg_Move(fp_State()); } // W: A1, H31
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_PointerAccessor() { CState Moved = fg_Move(*fp_StatePtr()); } // W: H33
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_LocalFromAccessor() { auto *p = fp_StatePtr(); CState Moved = fg_Move(*p); } // W: H34
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_Owned() { CState Old = fg_Move(*mp_pState.f_Get()); } // W: Z03
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_OwnedLocal() { auto *p = mp_pState.f_Get(); CState Old = fg_Move(*p); } // W: Z04
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_OwnedIndex() { CState Moved = fg_Move(mp_pState.f_Get()[0]); } // W: H67
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_RvalueLocal() { auto &&rState = fg_Move(mp_State); CState Moved(fg_Move(rState)); } // W: A3, H64
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_Given() { fg_Take(fg_Move(mp_State)); } // W: any function's `&&` parameter
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_Cast() { CState Moved = static_cast<CState &&>(mp_State); } // W: control (H63)
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_Assigned() { mp_Other = fg_Move(mp_State); } // C: mp_Other assigned and mp_State moved out, one diagnostic at one place (H59)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_Conditional() { CState Moved = fg_Move(fg_Cond() ? mp_State : mp_Other); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_Reference() { auto &rState = mp_State; CState Moved = fg_Move(rState); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)

		void f_Local() { CState Local; CState Moved = fg_Move(Local); } // C: a local holder of its own
		void f_Copy() { CState Copy = mp_State; CState Moved = fg_Move(Copy); } // C: a copy
		void f_ConstGiven() { fg_Keep(fg_Move(mp_State)); } // C: bound to a reference to const, not moved from
		void f_Read() { CState const &rState = mp_State; (void)rState.m_Other; } // C
		DMibActorPhase(Destroy) void f_InPhase() { CState Moved = fg_Move(mp_State); } // C: in its phase
		DMibActorPhase(Destroy) void f_InPhaseAccessor() { CState Moved = fg_Move(fp_State()); } // W: in its phase [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
	};

	struct CFlagApp : NMib::NConcurrency::CPhaseActor
	{
		CFlagged mp_Flags;
		CFlagged &fp_Flags() { return mp_Flags; }
		void f_Flag() { CFlagged Moved = fg_Move(fp_Flags()); } // W: the flag taken
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
	};
}
