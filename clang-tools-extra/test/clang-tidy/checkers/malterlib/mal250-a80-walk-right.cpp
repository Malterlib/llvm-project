// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 80 item 1 (the phase rows): the walk-right inventory's rows (reviews/walk-right-inventory-1.md) and the
// ninth review's L1, each a shape the walk reported rightly and the rows didn't.
// - #2: a type-erased callable's call operator (a member of a class template's specialization without a body, its
//   parameters the class template's own pack: what it calls is set at run time) is code that isn't known (T13): the
//   collection or a holder given to it by a changeable reference or pointer is given away, in a function of the
//   phases too.
// - #1: bytes made a pointer to the collection's class again designate it changeably (T6: what is done through the
//   cast back is judged where it is done), also after a round trip through `void *`.
// - #5: the cast back of what a closure's call on its `this` capture gives (the capture's open contents beside the
//   collection's place): every place it carries is of the class, so it designates them; a const call only reads.
// - L1: a `co_return` or `co_yield` of a value is a return (H4) whatever the promise's `return_value` takes it as:
//   a by-copy capture followed into a coroutine lambda's body and `co_return`ed is handed out there.
// Lines marked W must warn, C must stay clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;

template <typename t_CSignature>
struct TCErasedA80;
template <typename t_CReturn, typename... tp_CParams>
struct TCErasedA80<t_CReturn (tp_CParams...)>
{
	t_CReturn operator ()(tp_CParams... _Params) const;
};
template <typename t_CType>
struct TCOptionalA80
{
	void operator ()(t_CType &_Value) const;
};

struct CState
{
	DMibActorEntries(Destroy) CMap m_Items;
};

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	CState mp_State;
	TCFunction<TCFuture<CMap *> ()> mp_fKept;
	TCFunction<void ()> mp_fLater;
	TCFuture<CMap *> mp_Future;

	// #2: given to a type-erased callable.
	void f_E1() { TCErasedA80<void (CMap &)> fTake; fTake(mp_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_Items' is given away here, to 'operator()', where the ch{{.*}}
	DMibActorPhase(Destroy) TCFuture<int> fp_E2() { TCErasedA80<void (CMap &)> fTake; fTake(mp_Items); co_return 0; } // W (given away, also in its phase)
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'mp_Items' is given away here, to 'operator()', where the ch{{.*}}
	void f_E3() { TCErasedA80<void (CState &)> fTake; fTake(mp_State); } // W (a holder)
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_Items' is given away here, to 'operator()', where the che{{.*}}
	void f_E4() { TCErasedA80<void (CMap const &)> fRead; fRead(mp_Items); } // C (a reference to const only reads)
	void f_E5() { TCErasedA80<void (bool)> fCount; fCount(mp_Items.f_FindEqual(1) != nullptr); } // C (no view given)
	void f_E6() { TCOptionalA80<CMap> fNot; fNot(mp_Items); } // W (a parameter of the class's type, not its pack: a change at the call, H1)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_Items' is given here by non-const reference or pointer t{{.*}}

	// #1: the round trip through `void *` designates the collection again.
	void f_R1() { void *pV = &mp_Items; auto *pBack = static_cast<CMap *>(pV); (void)pBack; } // W (the conversion: a change where formed, H5)
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Items' has its address converted here to 'void *', throu{{.*}}
	DMibActorPhase(Destroy) TCFuture<int> fp_R2() { void *pV = &mp_Items; static_cast<CMap *>(pV)->f_Clear(); co_return 0; } // C (in its phase)
	void f_R3()
	{
		void *pV = &mp_State.m_Items; // W (the conversion)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_Items' has its address converted here to 'void *', throug{{.*}}
		auto *pBack = static_cast<CMap *>(pV);
		pBack->f_Clear(); // W (the removal through the cast back)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
	}
	void f_R4() { void const *pV = &mp_Items; (void)static_cast<CMap const *>(pV)->f_FindEqual(1); } // C (to const: only read)

	// #5: the cast back in a closure of what a call on its `this` capture gives.
	void const *fp_Raw() const { return &mp_Items; }
	void f_K1() { mp_fLater = [this] { (void)(*static_cast<CMap *>(const_cast<void *>(fp_Raw()))).f_FindEqual(1); }; } // C (a lookup reads)
	void f_K2() { mp_fLater = [this] { static_cast<CMap *>(const_cast<void *>(fp_Raw()))->f_Clear(); }; } // W (a removal in the closure)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}

	// L1: a by-copy capture `co_return`ed by a coroutine lambda.
	void f_L1() { (void)[pItems = &mp_Items]() -> TCFuture<CMap *> { co_return pItems; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}
	void f_L2() { mp_fKept = [pItems = &mp_Items]() -> TCFuture<CMap *> { co_return pItems; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}
	void f_L3() { mp_Future = [pItems = &mp_Items]() -> TCFuture<CMap *> { co_return pItems; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}
	void f_L4() { CMap *pItems = &mp_Items; mp_Future = [=]() -> TCFuture<CMap *> { co_return pItems; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'mp_Items' is returned here by non-const reference or pointe{{.*}}
	DMibActorPhase(Destroy) void fp_L5() { mp_fKept = [pItems = &mp_Items]() -> TCFuture<CMap *> { co_return pItems; }; } // C (made in its phase)
	void f_L6() { (void)[pItems = &mp_Items]() -> TCFuture<int> { co_return pItems->f_FindEqual(1) ? 1 : 0; }(); } // C (a number)
	void f_L7() { CMap const *pItems = &mp_Items; (void)[=]() -> TCFuture<CMap const *> { co_return pItems; }(); } // C (a pointer to const)
};
