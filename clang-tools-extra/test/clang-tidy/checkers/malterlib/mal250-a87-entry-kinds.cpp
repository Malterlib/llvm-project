// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/mal250-a87-entry-kinds.yaml'}}" -- -I %S/Inputs
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/mal250-a87-entry-kinds-conflict.yaml'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefix=CHECK-CONFLICT %s

// When several entries of an entry list name one function, the most specific decides (an entry with an arity over
// one without), never the list's order; equally specific entries with different kinds are a configuration error
// naming both (the key, the reporting side, decides then). Lines marked W must warn, C must stay clean.
// CHECK-CONFLICT: error: the entries 'NA87Kinds::TCMap::f_First=key' and 'NA87Kinds::TCMap::f_First' of the option 'EntryGivingMethods' name the same function with different kinds; keep one of them [clang-tidy-config]
// CHECK-CONFLICT: :[[@LINE+20]]:19: warning: 'mp_M' is declared to lose entries only in Destroy, but it has a changeable key of it changed here

#include "malterlib-actor-phase.h"
using namespace NMib;
using namespace NMib::NConcurrency;
namespace NA87Kinds
{
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		t_CKey *f_First();
		t_CKey *f_First(int _Index);
		void f_Clear();
	};
}
struct CA87App : CPhaseActor
{
	DMibActorEntries(Destroy) NA87Kinds::TCMap<CStr, int> mp_M;
	void f_Key() { *mp_M.f_First() = "x"; } // W: f_First=key, the only entry naming it
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_M' is declared to lose entries only in Destroy, but it has a changeable key of it changed here without the authority of those phases on its own object (names rule N1c)
	void f_Entry() { *mp_M.f_First(1) = "x"; } // C: f_First/1, the most specific: an entry (its value written)
};
