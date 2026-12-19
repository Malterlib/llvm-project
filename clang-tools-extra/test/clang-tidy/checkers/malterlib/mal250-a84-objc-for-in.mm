// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks -fobjc-exceptions
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %s -- -std=c++23 -fblocks -fobjc-exceptions -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=VERIFY

// Assignment 84 item 3 (the tenth review's o2.mm f_E1): the element variable of a fast enumeration, `for (id x in c)`,
// is made at each turn and ends at the turn's end, as a range-based `for`'s loop variable does: on the way back to the
// next turn (the body's end, `continue`) and on every way out of the loop (no element left, `break`, `return`, a jump
// out of an `@try`'s body with an `@finally` inside or around the loop). The lowering's verifier finds nothing (the
// second RUN line). Lines marked W must warn, C must stay clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<NMib::NStr::CStr, int>;
@interface CArray
- (unsigned long)countByEnumeratingWithState:(void *)state objects:(id *)buffer count:(unsigned long)len;
@end
CArray *g_pArray;
bool fg_Pick(id _Object);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	void f_Body() { for (id Object in g_pArray) { (void)Object; mp_Items.f_Clear(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_Jumps()
	{
		for (id Object in g_pArray)
		{
			if (fg_Pick(Object))
				continue;
			if (!Object)
				break;
			if (fg_Pick(g_pArray))
				return;
		}
		mp_Items.f_Clear(); // W: after the loop
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_Nested()
	{
		for (id Outer in g_pArray)
			for (id Inner in g_pArray)
				if (fg_Pick(Inner) && fg_Pick(Outer))
					break;
	} // C
	void f_FinallyInside()
	{
		for (id Object in g_pArray)
		{
			@try
			{
				if (fg_Pick(Object))
					break;
			}
			@finally
			{
				(void)Object;
			}
		}
	} // C
	void f_FinallyAround()
	{
		@try
		{
			for (id Object in g_pArray)
				if (fg_Pick(Object))
					return;
		}
		@finally
		{
		}
	} // C
	DMibActorPhase(Destroy) void fp_DestroyItems()
	{
		for (id Object in g_pArray)
		{
			(void)Object;
			mp_Items.f_Clear(); // C: in Destroy
		}
	}
};
// VERIFY: lowering-verify-roots
// VERIFY-NOT: lowering-verify{{ |-at }}
