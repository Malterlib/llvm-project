// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks -fobjc-exceptions
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %s -- -std=c++23 -fblocks -fobjc-exceptions -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=VERIFY

// Assignment 83 item 2 (the coordinator's design B): `@try`, `@catch` and `@finally` are lowered. Exceptions from an
// `@try`'s body go to its dispatch and its `@catch` handlers (`@catch (...)` catches all); its `@finally` is spliced on
// every way out of the body and the handlers: their ends, a `return` or `break` out, and the exceptional way (what the
// handlers throw and what none catches, which then goes on). A jump out of an `@finally` block is refused. Lines marked W
// must warn, C must stay clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<NMib::NStr::CStr, int>;
@interface CObject
- (void)send;
@end
CObject *g_pObject;
void fg_Read(CMap const &_Items);
struct CState
{
	int m_Value = 0;
};
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	TCMap<NMib::NStr::CStr, CState> mp_States;
	DMibActorEntryCleared(mp_States) CState *mp_pCurrent = nullptr;
	void f_TryBody()
	{
		@try
		{
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
		@catch (id Exception)
		{
		}
	}
	void f_Catch()
	{
		@try
		{
			[g_pObject send];
		}
		@catch (id Exception)
		{
			(void)Exception;
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
	}
	void f_CatchAll()
	{
		@try
		{
			[g_pObject send];
		}
		@catch (...)
		{
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
	}
	void f_Finally()
	{
		@try
		{
			fg_Read(mp_Items);
		}
		@finally
		{
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
	}
	void f_FinallyEmpty()
	{
		@try
		{
		}
		@finally
		{
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
	}
	void f_FinallyOnlyThrown()
	{
		@try
		{
			@throw g_pObject;
		}
		@finally
		{
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
	}
	void f_FinallyAfterCatchThrows()
	{
		@try
		{
			[g_pObject send];
		}
		@catch (id Exception)
		{
			@throw;
		}
		@finally
		{
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}
	}
	void f_FinallyOnReturn(bool _bLeave)
	{
		for (;;)
		{
			@try
			{
				if (_bLeave)
					return;
				break;
			}
			@finally
			{
				mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
			}
		}
	}
	void f_Reads()
	{
		@try
		{
			fg_Read(mp_Items); // C
		}
		@catch (id Exception)
		{
			fg_Read(mp_Items); // C
		}
		@finally
		{
			fg_Read(mp_Items); // C
		}
	}
	DMibActorPhase(Destroy) void f_InPhase()
	{
		@try
		{
			[g_pObject send];
		}
		@catch (...)
		{
			mp_Items.f_Clear(); // C
		}
		@finally
		{
			mp_Items.f_Clear(); // C
		}
	}
	void f_ClearedInFinally()
	{
		@try
		{
			mp_States.f_Remove("a"); // C (the pointer is cleared in the same step, by the @finally)
		}
		@finally
		{
			mp_pCurrent = nullptr;
		}
	}
	void f_NotClearedBeforeCall()
	{
		@try
		{
			mp_States.f_Remove("a"); // W (a call before the @finally clears the pointer)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_States' loses an entry here, but 'mp_pCurrent', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
			[g_pObject send];
		}
		@finally
		{
			mp_pCurrent = nullptr;
		}
	}
	void f_JumpOutOfFinally()
	{
		for (;;)
		{
			@try
			{
				mp_Items.f_Clear();
			}
			@finally
			{
				break; // W (refused: a jump out of an @finally block)
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'f_JumpOutOfFinally' is not analysed by the malterlib checks because it uses a jump out of an @finally block; nothing in it is verified or credited (DMibActorEntriesOf, DMibActorEntries)
			}
		}
	}
};
// (the lowering verified (Assignment 84 item 3))
// VERIFY: lowering-verify-roots
// VERIFY-NOT: lowering-verify{{ |-at }}
