// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The facts the lowering records of a translation unit where the collection rule runs (CLoweringStats::
// bCollectionFacts), each read by a rule here. Lines marked W must warn, C must stay clean.
// - A subscript's constant offset (CInstruction::Offset): Owner's collection reached through a pointer stepped by the
//   same known number is the same element (also actor-phase-literal-widths.cpp, mal250-a66-phase-rows-summaries.cpp).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;

struct CState
{
	DMibActorEntries(Owner) TCMap<CStr, int> m_Items;
};

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<int, int> mp_Items;
	CState *mp_pStates = nullptr;

	void f_SameElement()
	{
		auto Key = fg_RandomID(mp_pStates[2].m_Items);
		mp_pStates[2].m_Items[Key];
		mp_pStates[2].m_Items.f_Remove(Key); // C
	}
	void f_OtherElement()
	{
		auto Key = fg_RandomID(mp_pStates[2].m_Items);
		mp_pStates[2].m_Items[Key];
		mp_pStates[3].m_Items.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is declared to never lose entries and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key{{.*}}
	}
};
