// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 86, the flag sinks' cost (the coordinator's way 1): a unit that declares no collection the rule follows
// (no DMibActorEntries, no DMibActorEntryCleared) runs the phase rows only for the sinks of a phase flag's holders;
// only a root with such a sink in its own code is judged, for the flag. The sink is reported as before; a large
// function without one, which works on a listed container and casts const away from one, isn't judged: one
// gate exit at its code.
// W: reported, C: not.
#include "malterlib-actor-phase.h"

namespace NFlagSinksOnly
{
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);

	struct CFlagged
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
	};
	void fg_Take(CFlagged &&_Flags);

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		CFlagged mp_Flags;
		void f_Given() { fg_Take(fg_Move(mp_Flags)); } // W: given to a parameter of rvalue-reference type
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
	};

	using CMap = NMib::NContainer::TCMap<int, int>;
	CMap const &fg_Items();
	void fg_Unrelated()
	{
		CMap Map;
		Map[1] = 2;
		Map[2] = 3; // W [switch R3 section 10]
		if (auto *p = Map.f_FindEqual(1))
			*p = 4;
		Map.f_Remove(2);
		auto &Items = const_cast<CMap &>(fg_Items());
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		Items.f_Remove(1);
		for (int i = 0; i < 4; ++i)
			Map[i] = i;
		Map.f_Clear();
	} // C
}
