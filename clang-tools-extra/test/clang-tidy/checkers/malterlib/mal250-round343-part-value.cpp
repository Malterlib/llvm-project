// RUN: %check_clang_tidy -check-suffix=REFERENCE -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 343, stable-members finding 1: a DMibReturnsPart function whose
// result is a slot-typed value (an iterator returned by value), of a part
// that is a slot of that kind: in the parameter form the result is credited
// as the value the argument holds would be (a stored iterator given to it is
// refused as when read directly), never by the place the argument sits in;
// in the member and the object form it is a misuse at the declaration
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR343
{
	template <typename T> struct TCVector
	{
		struct CIterator
		{
			T &operator * () const;
			T *operator -> () const;
			CIterator &operator ++ ();
			bool operator != (CIterator const &) const;
		};
		T &operator [] (int);
		T const &operator [] (int) const;
		CIterator begin();
		CIterator begin() const;
		void f_Clear();
	};
}
using CIt = NR343::TCVector<int>::CIterator;
// Round 333's accepted list E form: the iterator root parameter returned by value.
CIt fg_Copy(DMibReturnsPart() CIt const &_It) { return _It; } // C
CIt fg_Plain(CIt const &_It) { return _It; }
struct CSelf
{
	DMibReturnsPart() CIt f_Self() const; // C since item 2: a result by value can hold a view of the object itself, so no misuse; verified where its body is
	CIt operator * () const;
};
struct CApp : CPhaseActor
{
	CApp() : m_It(m_Vec.begin()), m_ItConst(m_Vec.begin()) {}
	DMibReturnsPart(m_It) CIt f_It() const { return fg_Copy(m_It); } // W a copy of the position m_It holds, neither m_It nor a view of it: verified in the body since item 2
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:50: warning: 'f_It' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	TCFuture<int> f_Use()
	{
		CIt It = fg_Copy(m_It);
		int *p = &*fg_Copy(m_It);
		int *q = &*f_It();
		int *r = &*fg_Plain(m_It);
		CIt Const = fg_Copy(m_ItConst);
		co_await fg_Suspend();
		co_return *It + *p + *q + *r + *Const; // W It, p, q, Const (not reported by cc714de033be), r
// CHECK-MESSAGES-REFERENCE: :[[@LINE-1]]:14: warning: 'It' refers into the data of the actor and is used after a suspension, during which other {{.*}}
// CHECK-MESSAGES-REFERENCE: :[[@LINE-2]]:20: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES-REFERENCE: :[[@LINE-3]]:25: warning: 'q' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES-REFERENCE: :[[@LINE-4]]:30: warning: 'r' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES-REFERENCE: :[[@LINE-5]]:35: warning: 'Const' refers into the data of the actor and is used after a suspension, during which oth{{.*}}
	}
	TCFuture<int> f_Stable()
	{
		CIt It = fg_Copy(m_Stable.begin());
		int const *p = &*fg_Copy(m_Stable.begin());
		CIt Local = m_Stable.begin();
		CIt FromLocal = fg_Copy(Local);
		co_await fg_Suspend();
		co_return *It + *p + *FromLocal; // C (reported by cc714de033be): what the argument holds never changes
	}
	void f_Change() { m_Vec.f_Clear(); }
	NR343::TCVector<int> m_Vec;
	DMibSetInConstructor CIt m_It;
	CIt const m_ItConst;
	NR343::TCVector<int> const m_Stable;
};
