// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Shapes malterlib-actor-phase reports by the definition:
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
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator()', whose parameter '_Params', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) TCFuture<int> fp_E2() { TCErasedA80<void (CMap &)> fTake; fTake(mp_Items); co_return 0; } // W (given away, also in its phase)
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator()', whose parameter '_Params', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_E3() { TCErasedA80<void (CState &)> fTake; fTake(mp_State); } // C (a holder) [impl85 R3 section 6: passing a holder by reference is free, what the receiver does is judged in its body; W before]
	void f_E4() { TCErasedA80<void (CMap const &)> fRead; fRead(mp_Items); } // C (a reference to const only reads)
	void f_E5() { TCErasedA80<void (bool)> fCount; fCount(mp_Items.f_FindEqual(1) != nullptr); } // C (no view given)
	void f_E6() { TCOptionalA80<CMap> fNot; fNot(mp_Items); } // W (a parameter of the class's type, not its pack: a change at the call, H1)
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator()', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)

	// #1: the round trip through `void *` designates the collection again.
	void f_R1() { void *pV = &mp_Items; auto *pBack = static_cast<CMap *>(pV); (void)pBack; } // W (the conversion: a change where formed, H5)
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is converted here (BitCast) (names rule N1f)
	DMibActorPhase(Destroy) TCFuture<int> fp_R2() { void *pV = &mp_Items; static_cast<CMap *>(pV)->f_Clear(); co_return 0; } // W (in its phase) [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is converted here (BitCast) (names rule N1f)
	void f_R3()
	{
		void *pV = &mp_State.m_Items; // W (the conversion)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_Items' is declared to lose entries only in Destroy, but it is converted here (BitCast) (names rule N1f)
		auto *pBack = static_cast<CMap *>(pV);
		pBack->f_Clear(); // C (the removal through the cast back) [switch R2: reported where the rule puts it]
	}
	void f_R4() { void const *pV = &mp_Items; (void)static_cast<CMap const *>(pV)->f_FindEqual(1); } // C (to const: only read)

	// #5: the cast back in a closure of what a call on its `this` capture gives.
	void const *fp_Raw() const { return &mp_Items; }
	void f_K1() { mp_fLater = [this] { (void)(*static_cast<CMap *>(const_cast<void *>(fp_Raw()))).f_FindEqual(1); }; } // W (the conversion; the lookup itself reads) [impl85 R3 section 10 (a const view of bytes made a collection): reported where it is converted, whatever is done after; C before]
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: a pointer to no class is made here a changeable collection, which the names rule can't follow to its name (names rule N1f)
	void f_K2() { mp_fLater = [this] { static_cast<CMap *>(const_cast<void *>(fp_Raw()))->f_Clear(); }; } // W (a removal in the closure)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: a pointer to no class is made here a changeable collection, which the names rule can't follow to its name (names rule N1f)

	// L1: a by-copy capture `co_return`ed by a coroutine lambda.
	void f_L1() { (void)[pItems = &mp_Items]() -> TCFuture<CMap *> { co_return pItems; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_L2() { mp_fKept = [pItems = &mp_Items]() -> TCFuture<CMap *> { co_return pItems; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_L3() { mp_Future = [pItems = &mp_Items]() -> TCFuture<CMap *> { co_return pItems; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_L4() { CMap *pItems = &mp_Items; mp_Future = [=]() -> TCFuture<CMap *> { co_return pItems; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) void fp_L5() { mp_fKept = [pItems = &mp_Items]() -> TCFuture<CMap *> { co_return pItems; }; } // W (made in its phase) [switch R3 D3]
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_L6() { (void)[pItems = &mp_Items]() -> TCFuture<int> { co_return pItems->f_FindEqual(1) ? 1 : 0; }(); } // W (a number) [switch R3 D3]
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_L7() { CMap const *pItems = &mp_Items; (void)[=]() -> TCFuture<CMap const *> { co_return pItems; }(); } // C (a pointer to const)
};
