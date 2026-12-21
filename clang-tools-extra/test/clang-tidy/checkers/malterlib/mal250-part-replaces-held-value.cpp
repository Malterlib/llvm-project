// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A member function declared DMibReplacesHeldValue that gives a reference or a pointer (a variant's `f_Set<1>()`: the alternative it
// has just constructed) gives by its declaration the value now held: a part of the object it is called on, built from nothing it is
// given. A function declared DMibReturnsPart() that returns it on its own object (an optional's `f_GetOrCreate()`) is verified
// without the callee's body. Not so for a callee that isn't declared, or an object that isn't the function's own
// (another object's alternative). W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CVariantM
{
	template <int tf_iMember>
	DMibReplacesHeldValue int &f_Set();
	template <int tf_iMember>
	int &f_SetUndeclared();
	int m_Held = 0;
};
struct COptionalM : CVariantM
{
	DMibReturnsPart() int &f_GetOrCreate()
	{
		if (m_Held)
			return m_Held;
		return this->template f_Set<1>(); // C: the alternative it has just constructed
	}
	DMibReturnsPart() int &f_Undeclared()
	{
		return this->template f_SetUndeclared<1>(); // W: not declared: nothing proves it a part
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'f_Undeclared' is declared to return a part of what it is given (DMibReturnsPart), bu{{.*}}
	}
	DMibReturnsPart() int &f_Another(COptionalM &_Other)
	{
		return _Other.template f_Set<1>(); // W: the alternative of ANOTHER object
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'f_Another' is declared to return a part of what it is given (DMibReturnsPart), but w{{.*}}
	}
};
