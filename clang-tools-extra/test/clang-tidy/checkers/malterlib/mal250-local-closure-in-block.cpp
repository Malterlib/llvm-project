// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// The body of an Objective-C block is verified as a part of the function it is written in, and a closure written in it
// and called there (held by a local of the block, as in a function) is a part of the block's body (D2), as it is in a
// closure that leaves: an iterator of the collection copied into it and removed from there is a removal that needs
// authority, not a closure that can run later. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	void f_Function()
	{
		auto It = mp_M.f_GetIterator();
		auto fRemove = [It2 = It]() mutable { It2.f_Remove(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		fRemove();
	}
	void f_Block()
	{
		^{
			auto It = mp_M.f_GetIterator();
			auto fRemove = [It2 = It]() mutable { It2.f_Remove(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
			fRemove();
		}();
	}
	DMibActorPhase(Destroy) void fp_Block()
	{
		^{
			auto It = mp_M.f_GetIterator();
			auto fRemove = [It2 = It]() mutable { It2.f_Remove(); }; // C: authority
			fRemove();
		}();
	}
};
