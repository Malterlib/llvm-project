// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: reasons}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=REASONS
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: reasons}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | grep "reason.*fg_Unrelated$" | wc -l | FileCheck %s --check-prefix=UNRELATED

// Assignment 86, the flag sinks' cost (the coordinator's way 1): a unit that declares no collection the rule follows
// (no DMibActorEntries, no DMibActorEntryCleared) runs the phase rows only for the sinks of a phase flag's holders;
// only a root with such a sink in its own code is judged, for the flag. The sink is reported as before; a large
// function without one, which works on a listed container and casts const away from one, isn't judged: one
// gate exit at its code (FlagsOnlyNoSinkOwner: no sink is written in it), nothing else (the debug mode `reasons`).
// W: reported, C: not.
// REASONS: gate-reason {{.*}}mal250-a86-flag-sinks-only.cpp:[[@LINE+25]]:{{[0-9]+}} {{[0-9]+}} FlagsOnlyNoSinkOwner NFlagSinksOnly::fg_Unrelated
// UNRELATED: {{^ *1$}}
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
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: moving the object out takes 'm_bDestroyed', the flag of a phase, {{.*}}
	};

	using CMap = NMib::NContainer::TCMap<int, int>;
	CMap const &fg_Items();
	void fg_Unrelated()
	{
		CMap Map;
		Map[1] = 2;
		Map[2] = 3;
		if (auto *p = Map.f_FindEqual(1))
			*p = 4;
		Map.f_Remove(2);
		auto &Items = const_cast<CMap &>(fg_Items());
		Items.f_Remove(1);
		for (int i = 0; i < 4; ++i)
			Map[i] = i;
		Map.f_Clear();
	} // C
}
