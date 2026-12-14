// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks -fobjc-exceptions

// Assignment 82 (the tenth review's M1 to M5): the Objective-C statements are lowered as the C++ constructs they
// correspond to for this analysis, no longer refused: `@autoreleasepool` its body; `@synchronized` a call of code that
// isn't known given its object (the lock), then its body; `for (id x in c)` a loop over values that aren't views (an
// Objective-C object pointer is no view of a C++ object); `@throw` a throw. `@try` (with `@catch` or `@finally`) stays
// refused: the lowering routes exceptions only to a C++ `try`, and clang's graph has no `@finally` (the coordinator's
// STOP, Assignment 82). Lines marked W must warn, C must stay clean.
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
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but is{{.*}}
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
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but is{{.*}}
		}
	}
	void f_Enumerate()
	{
		for (id Object in g_pArray)
		{
			(void)Object;
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but is{{.*}}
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
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in Destroy, but is{{.*}}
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
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'f_Try' is not analysed by the malterlib checks because it uses an Objective-C statement{{.*}}
		{
			mp_Items.f_Clear();
		}
		@catch (id Exception)
		{
		}
	}
};
