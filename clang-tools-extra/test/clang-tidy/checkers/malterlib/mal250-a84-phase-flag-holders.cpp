// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The phase rows' holder
// judgement reports a held PHASE FLAG where the holder is moved out (bound to
// a parameter of rvalue-reference type), made again where it is (the reserved
// placement `new`, a placement function) or ended by `delete`, wherever the
// rows reach the holder (an accessor's result, an alias, a pointer), with the
// texts of the phase flags' rule. An assignment, a swap,
// an exchange, a clearing of an owner and an explicit destructor call stay the
// rule's own (checkFlagHolderAssignment, at the written target). The unit has
// no collection declared DMibActorEntries: the rows run for the flags' sinks.
// W: reported, C: not.
#include "malterlib-actor-phase.h"

namespace NMib
{
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &&_Value);
}

void *operator new(decltype(sizeof(0)) _Size, void *_pWhere) noexcept;

namespace NFlagHolders
{
	using NMib::fg_Move;

	struct CFlagged
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
	};
	struct CPlain
	{
		int m_Value = 0;
	};
	void fg_Take(CFlagged &&_Flags);
	void fg_TakePlain(CPlain &&_Plain);

	// A class that owns what it points to by hand (not an owner of OwnerTypes):
	// its destructor ends the holder, through a pointer only the rows follow.
	struct CHandOwner
	{
		CFlagged *m_pObject = nullptr;
		~CHandOwner() { delete m_pObject; } // W: a new report of the rows (a holder ended through a pointer member)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
	};

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		CFlagged mp_Flags;
		CFlagged *mp_pFlags = nullptr;
		CPlain mp_Plain;
		CFlagged &fp_Flags() { return mp_Flags; }

		void f_Accessor() { CFlagged Moved = fg_Move(fp_Flags()); } // W: through an accessor's result
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_Given() { fg_Take(fg_Move(mp_Flags)); } // W: given to a parameter of rvalue-reference type
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_Placement() { new (&mp_Flags) CFlagged{}; } // C: made again where it is
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_PlacementSet() { new (&mp_Flags) CFlagged{true}; } // C: as the rule had it, made again whatever it is made with
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:32: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_MemsetAlias() { auto *p = &mp_Flags; __builtin_memset(p, 0, sizeof(CFlagged)); } // W: through a local alias
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_Delete() { delete mp_pFlags; } // W: a new report of the rows (ended through a pointer member)
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
		void f_DeleteAccessor() { delete &fp_Flags(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
		void f_Parameter(CFlagged &_Flags) { CFlagged Moved = fg_Move(_Flags); } // W: what a parameter refers to
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)

		void f_RvalueParameter(CFlagged &&_Flags) { CFlagged Moved = fg_Move(_Flags); } // C: given to be moved from; the caller's binding is the move
		void f_Temporary() { fg_Take(CFlagged{}); } // C: a temporary of the full expression
		void f_Copy() { CFlagged Copy = mp_Flags; } // C: copied, not moved
		void f_Plain() { fg_TakePlain(fg_Move(mp_Plain)); } // C: holds no flag
		void f_Assign() { mp_Flags = {}; } // C: the rule's own (the assignment); the temporary `{}` moved from is no holder
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:21: warning: assigning the object overwrites 'm_bDestroyed', the flag of a phase, {{.*}}
	};
}
