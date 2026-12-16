// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 85 item 1: a `co_return` or `co_yield` is a return (H4) by the promise's value type, told from the
// promise's declarations (the parameter of its `return_value` / `yield_value`; of one that is a function template's
// specialization, whose parameter is deduced from the operand, the promise's own functions of that name that aren't
// templates). Of a reference to non-const the promise keeps a reference to what the operand designates: returned by
// non-const reference (a future or generator of a reference, a coroutine lambda's too). Otherwise the value is the
// promise's copy, as before: what it refers or points to is returned, by the type the promise's call takes it as. When
// the value type can't be told (a promise with only a generic function), the call's parameter as instantiated decides.
// Lines marked W must warn, C must stay clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
template <typename t_CValue>
struct TCGen
{
	struct promise_type
	{
		TCGen get_return_object();
		std::suspend_always initial_suspend() noexcept;
		std::suspend_always final_suspend() noexcept;
		std::suspend_always yield_value(t_CValue const &_Value);
		void return_void();
		void unhandled_exception();
	};
};
// A promise with only a generic `return_value`: what it keeps can't be told.
template <typename t_CValue>
struct TCGenericOnly
{
	struct promise_type
	{
		TCGenericOnly get_return_object();
		std::suspend_never initial_suspend() noexcept;
		std::suspend_never final_suspend() noexcept;
		template <typename tf_CValue>
		void return_value(tf_CValue &&_Value);
		void unhandled_exception();
	};
};
struct CHolder
{
	DMibActorEntries(Destroy) CMap m_Items;
};
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	CHolder mp_Holder;

	// A future of a reference to non-const.
	TCFuture<CMap &> f_R1() { co_return mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}
	TCFuture<CMap &> f_R2() { CMap &rItems = mp_Items; co_return rItems; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}
	TCFuture<CMap &> f_R3() { CMap *pItems = &mp_Items; co_return *pItems; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}
	TCFuture<CHolder &> f_R4() { co_return mp_Holder; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_Items' is returned here by non-const reference or pointer{{.*}}
	void f_R5() { (void)[this]() -> TCFuture<CMap &> { co_return mp_Items; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}
	DMibActorPhase(Destroy) TCFuture<CMap &> f_R6() { co_return mp_Items; } // C: in its phase

	// A generator of a reference to non-const.
	TCGen<CMap &> f_G1() { co_yield mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}
	TCGen<CHolder &> f_G2() { co_yield mp_Holder; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_Items' is returned here by non-const reference or pointer{{.*}}
	TCGen<CMap const &> f_G3() { co_yield mp_Items; } // C: a read
	TCGen<CMap *> f_G4() { co_yield &mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_Items' is kept here in memory that outlives 'f_G4', thro{{.*}}

	// A future of a pointer to non-const: what it points to is returned.
	TCFuture<CMap *> f_P1() { co_return &mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}
	TCFuture<CHolder *> f_P2() { co_return &mp_Holder; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_Items' is returned here by non-const reference or pointer{{.*}}

	// A reference to const: a read.
	TCFuture<CMap const &> f_C1() { co_return mp_Items; } // C
	// A pointer to const that the generic `return_value` is given as a pointer to non-const: kept where it is
	// returned (the decision of Assignment 67, review 2's d-summary-coroutine-virtual).
	TCFuture<CMap const *> f_C2() { co_return &mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}

	// An object: the promise's copy.
	TCFuture<CMap> f_O1() { co_return mp_Items; } // C
	// A holder given to the generic `return_value` by a parameter generic in it: judged at the call (T14), as before.
	TCFuture<CHolder> f_O2() { co_return mp_Holder; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}

	// What the promise keeps can't be told: the reference its call takes.
	TCGenericOnly<CMap &> f_U1() { co_return mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}
	TCGenericOnly<CMap> f_U2() { co_return mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}
};
