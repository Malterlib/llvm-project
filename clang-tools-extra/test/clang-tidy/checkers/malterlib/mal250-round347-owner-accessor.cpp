// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=REFERENCE -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 347, stable-members finding 1: whether a call is an accessor of a
// declared owner that gives one of its elements is one test for the credit,
// list B and list E (ownerAccessorGivesElement): the result is a pointer or
// reference to an element type or an iterator of that owner, the accessor
// isn't C-variadic, nor virtual unless final, and its arguments can't give
// anything back (lines marked // W must warn in one of the checks, // C must
// stay clean in both).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
TCFuture<int> fg_Suspend();
namespace NOther { struct CIterator { int const &operator * () const; }; }
namespace NR347
{
	template <typename T> struct TCVector
	{
		T &operator [] (int _Index);
		T const &operator [] (int _Index) const;
		virtual T const *f_Get(int _Index) const;
		T const *f_GetFinal(int _Index) const;
		T const *f_Find(int _Index, ...) const;
		NOther::CIterator f_Foreign() const;
	};
}
int const *fg_Virtual(DMibReturnsPart() NR347::TCVector<int> const &_Vector) { return _Vector.f_Get(0); } // W (not reported by e94503ca1f65)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:87: warning: 'fg_Virtual' is declared to return a part of what it is given (DMibReturnsPart), but what {{.*}}
int const *fg_Variadic(DMibReturnsPart() NR347::TCVector<int> const &_Vector, int const *_p) { return _Vector.f_Find(0, _p); } // W (not reported by e94503ca1f65)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:103: warning: 'fg_Variadic' is declared to return a part of what it is given (DMibReturnsPart), but what{{.*}}
NOther::CIterator fg_Foreign(DMibReturnsPart() NR347::TCVector<int> const &_Vector) { return _Vector.f_Foreign(); } // W (not reported by e94503ca1f65)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:94: warning: 'fg_Foreign' is declared to return a part of what it is given (DMibReturnsPart), but what {{.*}}
int const *fg_Plain(DMibReturnsPart() NR347::TCVector<int> const &_Vector) { return _Vector.f_GetFinal(0); } // C
// List B: a virtual accessor gives no proven entry.
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
namespace NR347
{
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		using value_type = T;
		void f_InsertLast(T *_p);
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		T const *f_GetFirst() const;
	};
	template <typename T> struct TCPool
	{
		virtual T *f_Virtual();
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		void f_Clear();
	};
}
struct CApp : CDistributedAppActor
{
	void f_Verify()
	{
		mp_Free.f_InsertLast(mp_Pool.f_GetFirst()); // C
		mp_Free.f_InsertLast(mp_Pool.f_Virtual()); // W (not reported by e94503ca1f65): a virtual accessor
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:24: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_Virtual' is called on it here, which the lists don't say keeps its entries (names rule N1a)
	}
	DMibActorEntries(Destroy) NR347::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR347::TCFree<CEntry> mp_Free;
};
// The credit: the same lookups written directly.
struct CHolds : CActor
{
	TCFuture<int> f_Use()
	{
		int const *p1 = m_Vector.f_Get(0);
		int const *p2 = m_Vector.f_Find(0, &m_Plain[0]);
		int const *p3 = &*m_Vector.f_Foreign();
		int const *p4 = m_Vector.f_GetFinal(0);
		co_await fg_Suspend();
		co_return *p1 + *p2 + *p3 + *p4; // W p1, p2, p3; C p4
// CHECK-MESSAGES-REFERENCE: :[[@LINE-1]]:14: warning: 'p1' refers into the data of the actor and is used after a suspension, during which other {{.*}}
// CHECK-MESSAGES-REFERENCE: :[[@LINE-2]]:20: warning: 'p2' refers into the data of the actor and is used after a suspension, during which other {{.*}}
// CHECK-MESSAGES-REFERENCE: :[[@LINE-3]]:26: warning: 'p3' refers into the data of the actor and is used after a suspension, during which other {{.*}}
	}
	NR347::TCVector<int> m_Plain;
	DMibSetInConstructor NR347::TCVector<int> m_Vector;
};
