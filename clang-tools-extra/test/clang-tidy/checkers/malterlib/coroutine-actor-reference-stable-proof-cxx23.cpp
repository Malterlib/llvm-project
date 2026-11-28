// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// What never changes, with what C++23 adds: an explicit object parameter as
// the object, also of an operator, a static operator(), and the implicit move
// of a returned parameter. Review round 318 of MAL-250 piece 1.

#include "malterlib-concurrency.h"

namespace NCxx23
{
	template <typename t_CValue>
	struct TCVector
	{
		t_CValue &operator [] (unsigned long _Index);
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CValue *data();
		t_CValue const *data() const;
	};

	struct CPicker
	{
		// The object is its first parameter, the argument its second.
		int const *operator () (this CPicker const &_Self, DMibReturnsPart() TCVector<int> const &_Values)
		{
			return &_Values[0];
		}
	};

	// A named call of a member function with an explicit object parameter
	// is given the object as its first argument, once.
	struct CNamedPicker
	{
		int const *f_Pick(this CNamedPicker const &_Self, DMibReturnsPart() int const *_pValue)
		{
			return _pValue;
		}
	};

	struct CStaticPicker
	{
		static int const *operator () (DMibReturnsPart() TCVector<int> const &_Values)
		{
			return &_Values[0];
		}
	};
}

using NCxx23::TCVector;

TCFuture<int> fg_Suspend();

// Declared to give a part of what it is given (DMibReturnsPart): credited by
// the declaration alone (VERIFY-GRAMMAR E), with the arguments bound as the
// call gives them, after an explicit object or a static operator's object.
int const *fg_Identity(DMibReturnsPart() int const *_pValue)
{
	return _pValue;
}
int const *fg_IdentityUndeclared(int const *_pValue)
{
	return _pValue;
}

struct CCxx23Actor : CActor
{
	// Clean: a member coroutine whose explicit object parameter names its
	// object.
	TCFuture<int> f_Explicit(this CCxx23Actor &_Self)
	{
		int const *pValue = &_Self.mp_Values[0];
		co_await fg_Suspend();
		co_return *pValue;
	}

	// Clean: a returned parameter, moved implicitly.
	TCFuture<int> f_ImplicitMove()
	{
		int const *pValue = fg_Identity(&mp_Values[0]);
		co_await fg_Suspend();
		co_return *pValue;
	}

	// Must warn: not declared so, whatever its body.
	TCFuture<int> f_Undeclared()
	{
		int const *pValue = fg_IdentityUndeclared(&mp_Values[0]);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Must warn: an operator with an explicit object parameter given what
	// changes; clean given what never changes.
	TCFuture<int> f_ExplicitOperatorChanging()
	{
		NCxx23::CPicker Picker;
		int const *pValue = Picker(mp_Changing);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_ExplicitOperatorStable()
	{
		NCxx23::CPicker Picker;
		int const *pValue = Picker(mp_Values);
		co_await fg_Suspend();
		co_return *pValue;
	}

	// The same of a static operator(), whose arguments follow the object.
	TCFuture<int> f_StaticOperatorChanging()
	{
		NCxx23::CStaticPicker Picker;
		int const *pValue = Picker(mp_Changing);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_StaticOperatorStable()
	{
		NCxx23::CStaticPicker Picker;
		int const *pValue = Picker(mp_Values);
		co_await fg_Suspend();
		co_return *pValue;
	}

	// Not credited given what changes, but clean: the lookup path doesn't
	// follow a named call of an explicit object member function into its
	// body, as it never has (pinned; credited, it would hide nothing).
	TCFuture<int> f_NamedChanging()
	{
		NCxx23::CNamedPicker Picker;
		int const *pValue = Picker.f_Pick(mp_Changing.data());
		co_await fg_Suspend();
		co_return *pValue;
	}

	TCFuture<int> f_NamedStable()
	{
		NCxx23::CNamedPicker Picker;
		int const *pValue = Picker.f_Pick(&mp_Values[0]);
		co_await fg_Suspend();
		co_return *pValue;
	}

	TCVector<int> const mp_Values;
	TCVector<int> mp_Changing;
};

// Round 320 (Opus 4, 5): the explicit object parameter of another class is
// another object; a pointer given to be set where the flow can't follow
// holds what can't be told.
struct COtherActor320 : CActor
{
	TCVector<int> const mp_Values;
};
void fg_SetPointer(int const *&_pValue);

struct CActor320 : CActor
{
	TCFuture<int> f_Other(this COtherActor320 &_Other)
	{
		int const *pValue = &_Other.mp_Values[0];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_Own(this CActor320 &_Self)
	{
		int const *pValue = &_Self.mp_Values[0];
		co_await fg_Suspend();
		co_return *pValue;
	}

	TCFuture<int> f_GivenToBeSet()
	{
		int const *pValue = &mp_Values[0];
		fg_SetPointer(pValue);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCVector<int> const mp_Values;
};
