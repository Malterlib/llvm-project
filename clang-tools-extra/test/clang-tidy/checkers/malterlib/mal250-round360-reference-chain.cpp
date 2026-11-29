// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 360, found by the widened differential: what a chain of local
// references each bound to a conditional over the one before designates is
// told in time linear in its length (referenceStatic), not once per path
// (2^32 here; the check never finished since round 320, so nothing in the
// translation unit was reported). The lines must stay clean and the run
// must end.
#include "malterlib-concurrency.h"
#define DAlias(d_Next, d_Previous) int &r##d_Next = _bChoose ? r##d_Previous : r##d_Previous
struct CApp : CActor
{
	TCFuture<int> f_Run(bool _bChoose)
	{
		auto Back = fg_ContinueRunningOnActor(fg_ThisActor(this));
		int Value = 0;
		int &r0 = Value;
		DAlias(1, 0);
		DAlias(2, 1);
		DAlias(3, 2);
		DAlias(4, 3);
		DAlias(5, 4);
		DAlias(6, 5);
		DAlias(7, 6);
		DAlias(8, 7);
		DAlias(9, 8);
		DAlias(10, 9);
		DAlias(11, 10);
		DAlias(12, 11);
		DAlias(13, 12);
		DAlias(14, 13);
		DAlias(15, 14);
		DAlias(16, 15);
		DAlias(17, 16);
		DAlias(18, 17);
		DAlias(19, 18);
		DAlias(20, 19);
		DAlias(21, 20);
		DAlias(22, 21);
		DAlias(23, 22);
		DAlias(24, 23);
		DAlias(25, 24);
		DAlias(26, 25);
		DAlias(27, 26);
		DAlias(28, 27);
		DAlias(29, 28);
		DAlias(30, 29);
		DAlias(31, 30);
		DAlias(32, 31);
		r32 = 1; // C: the coroutine's own local
		co_await Back;
		co_return r32; // C
	}
};
#undef DAlias
