// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 67 (the second review's B; SOLVER.md §9l "BY VALUE"): the view relation stops at depth 0 for a parameter
// or destination of class type taken by value; each way a by-value object carries a view of the collection is caught
// by another row, pinned here (the review's d-closures-by-value.cpp and d-handle-parameter-types.cpp): a closure that
// leaves (its capture's store), a store into a member of an object made by value, a handle's construction and copies.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
// Bodiless callees given a closure BY VALUE that holds a view of the collection.
template <typename t_FFunction>
void fg_LaterByValue(t_FFunction _fFunction);
template <typename t_FFunction>
void fg_LaterByRef(t_FFunction &&_fFunction);
struct CClosures : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	void f_C1() { fg_LaterByValue([pItems = &mp_Items] { pItems->f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_C2() { fg_LaterByValue([&Items = mp_Items] { Items.f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_C3() { auto fClear = [pItems = &mp_Items] { pItems->f_Clear(); }; fg_LaterByValue(fClear); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_C4() { fg_LaterByRef([pItems = &mp_Items] { pItems->f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_C5() { auto fClear = [pItems = &mp_Items] { pItems->f_Clear(); }; fg_LaterByRef(fClear); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_C6() { fg_LaterByValue([this] { mp_Items.f_Clear(); }); } // W (control: the closure's own root)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};
namespace std
{
	template <class E>
	class initializer_list
	{
		const E *__begin_;
		decltype(sizeof(0)) __size_;
		constexpr initializer_list(const E *b, decltype(sizeof(0)) s) : __begin_(b), __size_(s) {}
	public:
		constexpr initializer_list() : __begin_(nullptr), __size_(0) {}
		constexpr const E *begin() const { return __begin_; }
		constexpr const E *end() const { return __begin_ + __size_; }
	};
}
// Bodiless callees given an iterator in forms whose parameter type isn't the iterator's class.
void fg_TakeList(std::initializer_list<CMap::CIterator> _Its);
void fg_TakeVoid(void *_pIt);
void fg_TakeConstVoid(void const *_pIt);
struct CItPtr { CMap::CIterator *m_pIt; };
void fg_TakeItPtr(CItPtr const &_Holder);
template <typename... tp_CType> void fg_TakePack(tp_CType const &..._Values);
struct CErased { template <typename t_CType> CErased(t_CType const &_Value); };
void fg_TakeErased(CErased _Erased);
struct CHandles : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	void f_H1() { auto It = mp_Items.f_GetIterator(); fg_TakeList({It}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here where the body doesn't follow it,, which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_H2() { auto It = mp_Items.f_GetIterator(); fg_TakeVoid(&It); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is converted here (BitCast) (names rule N1f)
	void f_H3() { auto It = mp_Items.f_GetIterator(); fg_TakeConstVoid(&It); } // C (a const view of an iterator given as void const *) [impl85 R3 section 10 (Decided not defects): an address given as void const * is a const view given to a declaration taking a pointer to const; W before, the coordinator confirmed]
	void f_H4() { auto It = mp_Items.f_GetIterator(); CItPtr Holder{&It}; fg_TakeItPtr(Holder); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into the member 'm_pIt', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_H5() { auto It = mp_Items.f_GetIterator(); fg_TakePack(1, It); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Values', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_H6() { auto It = mp_Items.f_GetIterator(); fg_TakeErased(It); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_H7() { auto It = mp_Items.f_GetIterator(); for (auto Each : {It}) Each.f_Remove(); } // W (a removal)
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here where the body doesn't follow it,, which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
};
