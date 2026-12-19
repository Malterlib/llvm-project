// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks -fobjc-exceptions
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %s -- -std=c++23 -fblocks -fobjc-exceptions -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=VERIFY

// Assignment 82 (the tenth review's M1 to M5): the Objective-C statements are lowered as the C++ constructs they
// correspond to for this analysis, no longer refused: `@autoreleasepool` its body; `@synchronized` a call of code that
// isn't known given its object (the lock), then its body; `for (id x in c)` a loop over values that aren't views (an
// Objective-C object pointer is no view of a C++ object); `@throw` a throw. `@try` (with `@catch` or `@finally`) stayed
// refused in Assignment 82 (the coordinator's STOP); Assignment 83 lowers it (mal250-a83-objc-try.mm). Lines marked W
// must warn, C must stay clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<NMib::NStr::CStr, int>;
@interface CArray
- (unsigned long)countByEnumeratingWithState:(void *)state objects:(id *)buffer count:(unsigned long)len;
@end
CArray *g_pArray;
void fg_Read(CMap const &_Items);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	void f_Sync()
	{
		@synchronized(g_pArray)
		{
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
	}
	void f_SyncReads() // C
	{
		@synchronized(g_pArray)
		{
			fg_Read(mp_Items);
		}
	}
	void f_Pool()
	{
		@autoreleasepool
		{
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
	}
	void f_Enumerate()
	{
		for (id Object in g_pArray)
		{
			(void)Object;
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
	}
	void f_EnumerateReads() // C
	{
		for (id Object in g_pArray)
		{
			(void)Object;
			fg_Read(mp_Items);
		}
	}
	void f_Throw() // C
	{
		@throw g_pArray;
	}
	void f_ThrowAfter(bool _bFail)
	{
		if (_bFail)
			@throw g_pArray;
		mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	DMibActorPhase(Destroy) TCFuture<int> fp_DestroyItems()
	{
		@synchronized(g_pArray)
		{
			mp_Items.f_Clear(); // C: in Destroy
		}
		for (id Object in g_pArray)
		{
			(void)Object;
			mp_Items.f_Clear(); // C: in Destroy
		}
		co_return 0;
	}
	void f_Try()
	{
		@try
		{
			mp_Items.f_Clear(); // W (Assignment 83: `@try` lowered, mal250-a83-objc-try.mm)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
		@catch (id Exception)
		{
		}
	}
};
// (the lowering verified (Assignment 84 item 3: the element of `for (id x in c)` is made at each turn and ends at its end))
// VERIFY: lowering-verify-roots
// VERIFY-NOT: lowering-verify{{ |-at }}
