// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 321 CREDIT shapes C15, C16, C19-C21, C23-C26 of the members that never change: an array given by reference, a temporary pointer, a future member function that replaces it, a pointer or a mutable member in a stable argument, an iterator at its argument, a pointer an iterator gives by value, an early return in a return operand, an iterator moved by its own member function (lines marked // W must warn, // C must stay clean)
#include "mal250-round319-stable.h"
namespace NReview
{
	template <class T> struct TCVector
	{
		using value_type = T;
		struct CIterator
		{
			T const *m_p;
			T const &operator * () const { return *m_p; }
			CIterator &operator ++ () { ++m_p; return *this; }
			bool operator == (CIterator const &_Other) const { return m_p == _Other.m_p; }
		};
		struct CValueIterator
		{
			T const *m_pSlot;
			T operator * () const { return *m_pSlot; }
		};
		T const &operator [] (int) const;
		T &operator [] (int);
		T const *data() const;
		T *data();
		CIterator fromFallback(T const &_Fallback) const { return {&_Fallback}; }
		T const *fromScalar(T const &_Fallback) const { return &_Fallback; }
		int const *fromArray(int const (&_Array)[2]) const { return _Array; }
		template <class U> int const *fromMember(U const &_Holder) const { return &_Holder.m_N; }
		template <class U> int const *fromPointerMember(U const *_pHolder) const { return _pHolder->m_pN; }
		CValueIterator valueBegin() const { return {data()}; }
		void clear();
	};
}
struct CArrayEntry { int m_A[2]; };
struct CMutableEntry { mutable int m_N; };
struct CPointerEntry { int const *m_pN; };
inline CPointerEntry g_PointerEntry{};
template <class T> T const &fg_Id(T const &_Value) { return _Value; }
template <class T> T const *fg_Slot(T const &_Value) { return &_Value; }
struct CStable : CActor
{
	// C15: an array given by reference to const.
	TCFuture<int> f_Array()
	{
		auto p = mp_Fixed.fromArray(mp_Arrays[0].m_A);
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Scalar()
	{
		auto p = mp_Fixed.fromScalar(mp_Ints[0]);
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// C16: the temporary that holds a stable pointer.
	TCFuture<int> f_TemporaryRef()
	{
		auto const &p = fg_Id(&mp_StdFixed[0]);
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_TemporarySlot()
	{
		auto p = fg_Slot(&mp_StdFixed[0]);
		co_await fg_Suspend();
		co_return **p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_ExtendedTemporary()
	{
		auto const &p = &mp_StdFixed[0];
		co_await fg_Suspend();
		co_return *p; // C
	}
	// C21: a mutable member of a stable argument.
	TCFuture<int> f_MutableMember()
	{
		auto p = mp_Fixed.fromMember(mp_FixedMutable);
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// C20: a pointer stored in a stable or static argument.
	TCFuture<int> f_PointerInStable()
	{
		auto p = mp_Fixed.fromPointerMember(&mp_FixedPointer);
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_PointerInStatic()
	{
		g_PointerEntry.m_pN = &mp_Ints[0];
		auto p = mp_Fixed.fromPointerMember(&g_PointerEntry);
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// C23: an iterator at what it is given.
	TCFuture<int> f_IteratorFallback()
	{
		auto It = mp_Fixed.fromFallback(mp_Ints[0]);
		co_await fg_Suspend();
		co_return *It; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'It' refers into the data of the actor and is used after a s{{.*}}
	}
	// C24: a pointer loaded by an iterator's by-value operator *.
	TCFuture<int> f_IteratorValue()
	{
		int const *p = *mp_FixedPointers.valueBegin();
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// C25: an early return in a return operand.
	int const *fp_Pick(bool _b) const
	{
		return mp_StdFixed.data() + ({ if (_b) return mp_StdChanging.data(); 0; });
	}
	TCFuture<int> f_Pick(bool _b)
	{
		int const *p = fp_Pick(_b);
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// C19: a future method that replaces its object.
	TCFuture<int const *> fp_FindStable() { co_return mp_StdFixed.data(); }
	TCFuture<int const *> fp_FindChanging() { co_return mp_StdChanging.data(); }
	TCFuture<int> f_Replaced()
	{
		auto p = co_await fp_FindStable().f_ReplaceWith(fp_FindChanging());
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Moved()
	{
		auto p = co_await fp_FindStable().f_Move();
		co_await fg_Suspend();
		co_return *p; // W (VERIFY-GRAMMAR E: neither f_Move nor the co_return followed)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	NReview::TCVector<int> const mp_Fixed;
	NReview::TCVector<int> mp_Ints;
	NReview::TCVector<CArrayEntry> mp_Arrays;
	NReview::TCVector<int const *> const mp_FixedPointers;
	std::vector<int> const mp_StdFixed;
	std::vector<int> mp_StdChanging;
	CMutableEntry const mp_FixedMutable{42};
	CPointerEntry const mp_FixedPointer{};
	int const mp_FixedInt = 3;
};
// C26: an iterator moved by its own non-const member function.
namespace NIter
{
	template <typename t_CValue>
	struct TCVector
	{
		struct CConstIterator
		{
			t_CValue const &operator * () const;
			CConstIterator &operator ++ ();
			void f_Set(TCVector const &_Other);
		};
		CConstIterator f_GetIterator() const;
		t_CValue *mp_pData;
	};
}
struct CIterators : CActor
{
	TCFuture<int> f_ConstSet()
	{
		auto It = mp_ConstValues.f_GetIterator();
		It.f_Set(mp_Plain);
		co_await fg_Suspend();
		co_return *It; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'It' refers into the data of the actor and is used after a s{{.*}}
	}
	TCFuture<int> f_Clean()
	{
		auto It = mp_ConstValues.f_GetIterator();
		co_await fg_Suspend();
		co_return *It; // C
	}
	NIter::TCVector<int> const mp_ConstValues;
	NIter::TCVector<int> mp_Plain;
};
