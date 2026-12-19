// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A `co_return` or a `co_yield` is a return by the promise's value type (H4): a reference kept, or a pointer the
// promise takes by value, returned as by a `return` of it from a function of that result type (to non-const:
// reported; to const: a read, also of a holder given to a generic `return_value`); a promise's own non-template
// function decides only when the call could select it for the operand's type; a holder copied into a promise of
// a value given to a generic `return_value` is given to it (R4). Lines marked W must warn, C must stay clean.
#include "malterlib-actor-phase.h"
using namespace NMib;
using namespace NMib::NConcurrency;
namespace std { template <typename T> T const &as_const(T &_v) noexcept { return _v; } }
namespace NC
{
	struct CEntry
	{
		int m_Value = 0;
	};
	using CEntries = TCMap<int, CEntry>;
	struct CHolder
	{
		DMibActorEntries(Destroy) CEntries m_Items;
	};
	template <typename t_CValue>
	struct TCGen
	{
		struct promise_type
		{
			TCGen get_return_object();
			std::suspend_always initial_suspend() noexcept;
			std::suspend_always final_suspend() noexcept;
			std::suspend_always yield_value(t_CValue _Value);
			void return_void();
			void unhandled_exception();
		};
	};
	// return_value overloaded on const: which one the call selects decides.
	struct COverloaded
	{
		struct promise_type
		{
			COverloaded get_return_object();
			std::suspend_never initial_suspend() noexcept;
			std::suspend_never final_suspend() noexcept;
			void return_value(CEntries &_Items);
			void return_value(CEntries const &_Items);
			void unhandled_exception();
		};
	};
	// A template return_value that keeps the address of what it is given, beside a non-template one for another
	// type: the sibling that can't take the operand decides "what the promise keeps".
	struct CKeepsAddress
	{
		struct promise_type
		{
			CKeepsAddress get_return_object();
			std::suspend_never initial_suspend() noexcept;
			std::suspend_never final_suspend() noexcept;
			void *m_pKept = nullptr;
			template <typename U>
			void return_value(U &&_Value) { m_pKept = &_Value; }
			void return_value(int _Code);
			void unhandled_exception();
		};
	};
	// The same template alone (no sibling): can't be told, the instantiated parameter decides.
	struct CKeepsAddressOnly
	{
		struct promise_type
		{
			CKeepsAddressOnly get_return_object();
			std::suspend_never initial_suspend() noexcept;
			std::suspend_never final_suspend() noexcept;
			void *m_pKept = nullptr;
			template <typename U>
			void return_value(U &&_Value) { m_pKept = &_Value; }
			void unhandled_exception();
		};
	};
	// return_value inherited from a base promise.
	struct CPromiseBase
	{
		void return_value(CEntries &_Items);
	};
	struct CInherited
	{
		struct promise_type : CPromiseBase
		{
			CInherited get_return_object();
			std::suspend_never initial_suspend() noexcept;
			std::suspend_never final_suspend() noexcept;
			void unhandled_exception();
		};
	};
	// A template return_value whose non-template sibling comes from a base by a using-declaration.
	struct CPromiseBaseCopy
	{
		void return_value(CEntries _Items);
	};
	struct CUsing
	{
		struct promise_type : CPromiseBaseCopy
		{
			using CPromiseBaseCopy::return_value;
			CUsing get_return_object();
			std::suspend_never initial_suspend() noexcept;
			std::suspend_never final_suspend() noexcept;
			template <typename U>
			void return_value(U &_Value);
			void unhandled_exception();
		};
	};

	// A promise that takes a pointer by value.
	struct CPtrByValue
	{
		struct promise_type
		{
			CPtrByValue get_return_object();
			std::suspend_never initial_suspend() noexcept;
			std::suspend_never final_suspend() noexcept;
			void return_value(CEntries *_pItems);
			void unhandled_exception();
		};
	};

	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CEntries mp_Items;
		DMibActorEntries(Destroy) TCMap<CStr, int> mp_Keys;
		CHolder mp_Holder;

		TCFuture<CEntries &> f_R01() { co_return mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCFuture<CEntries const &> f_R02() { co_return mp_Items; } // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCFuture<CEntries *> f_R03() { CEntries *p = &mp_Items; co_return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCFuture<CEntries const *> f_R04() { CEntries const *p = &mp_Items; co_return p; } // C: a pointer to const, held in a pointer to const
		TCFuture<CEntries> f_R05() { co_return mp_Items; } // W: a copy [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCFuture<CEntries> f_R06() { co_return fg_Move(mp_Items); } // W: moved out
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is moved from here without the authority of those phases on its own object (names rule N1e)
		TCFuture<CHolder> f_R07() { co_return fg_Move(mp_Holder); } // W: a holder moved out
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		TCFuture<CHolder const &> f_R08() { co_return mp_Holder; } // C
		TCFuture<CHolder &> f_R09() { co_return mp_Holder; } // C [switch R1: a holder handed on keeps its annotation]
		TCFuture<CEntries::CIterator> f_R10() { co_return mp_Items.f_GetIterator(); } // W: a handle returned
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCFuture<CEntry *> f_R11() { co_return mp_Items.f_FindEqual(1); } // C: an entry (L7)
		TCFuture<CStr *> f_R12() { co_return mp_Keys.f_FindSmallestKey(); } // W: a key through non-const (T2)
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_Keys' is declared to lose entries only in Destroy, but it gives a changeable key of it away here without the authority of those phases on its own object (names rule N1c)
		TCFuture<CStr const *> f_R13() { co_return static_cast<TCMap<CStr, int> const &>(mp_Keys).f_FindSmallestKey(); } // C
		TCFuture<CEntries &> f_R14(bool _b) { if (_b) co_return mp_Items; co_return mp_Holder.m_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// CHECK-MESSAGES: :[[@LINE-2]]:79: warning: 'm_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCFuture<CEntries &> f_R15(bool _b) { co_return _b ? mp_Items : mp_Holder.m_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCFuture<CEntries &> f_R16() { auto &r = mp_Holder; co_return r.m_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'm_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)

		COverloaded f_O01() { co_return mp_Items; } // W: the non-const overload keeps a reference
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Items', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		COverloaded f_O02() { co_return static_cast<CEntries const &>(mp_Items); } // C: the const one
		CKeepsAddress f_O03() { co_return mp_Items; } // W: the template keeps the address (its sibling is for an int)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		CKeepsAddressOnly f_O04() { co_return mp_Items; } // W: can't be told: the reference the call takes
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		CInherited f_O05() { co_return mp_Items; } // W: an inherited return_value(CEntries &)
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Items', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		CUsing f_O06() { co_return mp_Items; } // C: the call selects the non-template copy (both identity conversions)

		CPtrByValue f_O07() { co_return &mp_Items; } // W: a pointer by value to return_value
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_pItems', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		CPtrByValue f_O08() { CEntries *p = &mp_Holder.m_Items; co_return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'm_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_pItems', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCGen<CEntries *> f_G01() { co_yield &mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'yield_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCGen<CEntries const *> f_G02() { co_yield &mp_Items; } // C
		TCGen<CEntries &> f_G03() { co_yield mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'yield_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCGen<CEntries::CIterator> f_G04() { co_yield mp_Items.f_GetIterator(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCGen<CEntries> f_G05() { co_yield mp_Items; } // C: a copy
		TCGen<CStr *> f_G06() { co_yield mp_Keys.f_FindSmallestKey(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_Keys' is declared to lose entries only in Destroy, but it gives a changeable key of it away here without the authority of those phases on its own object (names rule N1c)
		TCGen<CHolder *> f_G07() { for (int i = 0; i < 2; ++i) co_yield &mp_Holder; } // C [switch R1: a holder handed on keeps its annotation]
		TCGen<CEntries *> f_G09() { CEntries *p = &mp_Items; co_yield p; } // W: a local pointer yielded by value
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'yield_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCGen<CEntries *> f_G10() { co_yield &mp_Holder.m_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'yield_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		TCGen<CHolder *> f_G11() { co_yield &mp_Holder; } // C [switch R1: a holder handed on keeps its annotation]
		TCGen<CEntries::CIterator *> f_G12() { static CEntries::CIterator It; co_yield &It; } // C: nothing of the collection
		DMibActorPhase(Destroy) TCGen<CEntries &> f_G08() { co_yield mp_Items; } // W: in its phase [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'yield_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)

		void f_L01() { (void)[this]() -> TCFuture<CEntries *> { co_return &mp_Items; }(); } // W: a coroutine lambda
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_L02() { auto fGen = [this]() -> TCGen<CEntries &> { co_yield mp_Items; }; (void)fGen(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'yield_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_L03() { (void)[this]() -> TCFuture<CEntries const &> { co_return mp_Items; }(); } // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		CApp() { (void)[this]() -> TCFuture<CEntries &> { co_return mp_Items; }(); } // W: H4: a coroutine lambda made in a constructor, the closure's, leaves
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	};
}
