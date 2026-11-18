// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A member declared DMibSetInConstructor is changed only by the constructors
// and the destructor of its class, and the const of a member that is const
// itself isn't cast away to change it: what coroutines keep across
// suspensions as what never changes.

#include "malterlib-concurrency.h"

namespace NSetInConstructor
{
	template <typename t_CValue>
	struct TCVector
	{
		TCVector();
		TCVector(TCVector const &_Other);
		TCVector(TCVector &&_Other);
		TCVector &operator = (TCVector const &_Other);
		TCVector &operator = (TCVector &&_Other);
		t_CValue &operator [] (unsigned long _Index);
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CValue const *begin() const;
		t_CValue const *end() const;
		unsigned long f_GetLen() const;
		void f_Insert(t_CValue const &_Value);
		void f_Clear();
	};
}

using NSetInConstructor::TCVector;

void fg_Fill(TCVector<int> &_Values);
int fg_Sum(TCVector<int> const &_Values);

struct CState
{
	CState();
	CState(CState &&_Other);
	CState &operator = (CState &&_Other);

	DMibSetInConstructor TCVector<int> m_Values;
	int m_Count = 0;
};

struct CApp : CActor
{
	// Made: in a constructor, also in a lambda it calls where it is made.
	CApp(TCVector<int> _Values)
		: mp_Values(fg_Move(_Values))
	{
		mp_Values.f_Insert(1);
		[&] { mp_Values.f_Insert(2); }();
		fg_Fill(mp_Values);
		const_cast<TCVector<int> &>(mp_Const).f_Clear();
	}

	// Ended: in the destructor.
	~CApp()
	{
		mp_Values.f_Clear();
	}

	// Read through what is const, or by a member function that is const.
	int f_Read() const
	{
		return mp_Values[0] + int(mp_Values.f_GetLen()) + fg_Sum(mp_Values);
	}

	int f_ReadThroughAlias()
	{
		auto const &Values = mp_Values;
		int Sum = 0;
		for (int Value : Values)
			Sum += Value;
		return Sum + (sizeof(mp_Values[0]) > 0 ? 1 : 0);
	}

	// A cast of a const member that is only read changes nothing.
	int f_CastRead()
	{
		return int(const_cast<TCVector<int> &>(mp_Const).f_GetLen());
	}

	// Changed in a member function.
	void f_Insert()
	{
		mp_Values.f_Insert(3);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
	}

	void f_Assign()
	{
		mp_Values = TCVector<int>();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
	}

	// Through a non-const subscript, also when only read, which can change it.
	int f_Subscript()
	{
		return mp_Values[0];
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
	}

	// Through a reference to it that isn't to const.
	void f_Alias()
	{
		auto &Values = mp_Values;
		Values.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
	}

	// Given to what can change it.
	void f_Given()
	{
		fg_Fill(mp_Values);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
	}

	// A lambda made in a constructor that isn't called there runs later.
	void f_Later();

	// The object that holds one replaced or moved from.
	void f_ReplaceHolder()
	{
		mp_State = CState();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
	}

	CState f_TakeHolder()
	{
		CState Taken(fg_Move(mp_State));
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
		return Taken;
	}

	// Changed through the object that holds it, outside its class's
	// constructors.
	void f_ChangeInHolder()
	{
		mp_State.m_Values.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
	}

	// The const of a member that is const itself cast away to change it.
	void f_CastAway()
	{
		const_cast<TCVector<int> &>(mp_Const).f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Const' is const, which coroutines rely on to keep what t{{.*}}
	}

	void f_CastAwayAddress()
	{
		*const_cast<int *>(&mp_ConstArray[0]) = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_ConstArray' is const, which coroutines rely on to keep w{{.*}}
	}

	// The member itself moved out.
	TCVector<int> f_TakeValues()
	{
		TCVector<int> Taken(fg_Move(mp_Values));
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
		return Taken;
	}

	DMibSetInConstructor TCVector<int> mp_Values;
	TCVector<int> const mp_Const;
	int const mp_ConstArray[2] = {1, 2};
	CState mp_State;
	TCVector<int> mp_Plain;
};

struct CLater : CActor
{
	CLater()
	{
		m_fLater = [this] { mp_Values.f_Clear(); };
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
	}

	TCFunction<void ()> m_fLater;
	DMibSetInConstructor TCVector<int> mp_Values;
};

// A constructor of a derived class isn't one of the class that declares it.
struct CDerived : CState
{
	CDerived()
	{
		m_Values.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
	}
};

CState::CState()
{
	m_Values.f_Insert(1);
}

CState::CState(CState &&_Other)
	: m_Values(fg_Move(_Other.m_Values))
{
}
