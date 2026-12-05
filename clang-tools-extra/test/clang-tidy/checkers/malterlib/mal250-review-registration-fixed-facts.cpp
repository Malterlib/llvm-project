// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// A coroutine with a resume registration (`fg_OnResume`, a promise of CFutureCoroutineContext) is lowered twice, the
// second time with where the callbacks run (lowerRoot). The second lowering wasn't given the first's facts of the
// members that never change (bFixedFacts), so its IR, the one solved, had none of them: a holder swapped or
// assigned wasn't reported (f_reg_swap, f_reg_assign), and a read through a non-const begin of a declared owner was
// taken for a change (f_reg_read). The same functions without a registration (f_plain_*) were right. The second
// lowering gets them now, and the accounting of the debug mode is the second's; both engines report the same.
// Marks: // W wrong, // C correct code.
#include "malterlib-actor-phase.h"
namespace NMib::NConcurrency
{
	// A promise of the framework's resume registrations (CONTRACTS.md §1.C.5).
	struct CFutureCoroutineContext
	{
		void unhandled_exception();
		std::suspend_never initial_suspend() noexcept;
		std::suspend_never final_suspend() noexcept;
	};
	struct CResumeFuture
	{
		struct promise_type : CFutureCoroutineContext
		{
			CResumeFuture get_return_object();
			void return_void();
		};
	};
}
using namespace NMib::NConcurrency;
using namespace NMib::NContainer;
inline int g_I;
TCFuture<int> fg_Wait();
template <typename T> void fg_Swap(T &_A, T &_B);
struct CHold { DMibSetInConstructor int m_S = 0; int m_Other = 0; };
struct CActorR : CActor
{
	CHold m_Hold;
	CResumeFuture f_reg_swap(CHold &_Other) { auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer { return {}; }); fg_Swap(m_Hold, _Other); co_return; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:125: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:125: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CResumeFuture f_plain_swap(CHold &_Other) { co_await fg_Wait(); fg_Swap(m_Hold, _Other); co_return; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:66: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:66: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CResumeFuture f_reg_assign() { auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer { return {}; }); m_Hold = CHold{}; co_return; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:114: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:114: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CResumeFuture f_reg_other() { auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer { return {}; }); m_Hold.m_Other = 1; co_return; } // C
	DMibSetInConstructor TCMap<int, int> m_M;
	CResumeFuture f_reg_write() { auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer { return {}; }); auto It = m_M.f_GetIterator(); *It = 1; co_return; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:123: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:123: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CResumeFuture f_reg_read() { auto OnResume = co_await fg_OnResume([&]() -> CExceptionPointer { return {}; }); auto It = m_M.begin(); g_I = *It; co_return; } // C
	CResumeFuture f_plain_write() { co_await fg_Wait(); auto It = m_M.f_GetIterator(); *It = 1; co_return; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:64: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:64: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	CResumeFuture f_plain_read() { co_await fg_Wait(); auto It = m_M.begin(); g_I = *It; co_return; } // C
};
