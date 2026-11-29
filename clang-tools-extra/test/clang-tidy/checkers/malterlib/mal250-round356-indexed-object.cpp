// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 356, stable-members finding 1: the object and parameter forms of
// list E prove nothing through `this`, a parameter's address or a local
// naming the object once it is indexed or offset INSIDE the expression, as
// when it is stepped; an element indexed inside a member array is a part
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CItem
{
	DMibReturnsPart() int const &f_Indexed() const { CItem const *p = this; return p[1].m_X; } // W (not reported by 7621b778fe18): a local naming the object, indexed
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'f_Indexed' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may n{{.*}}
	DMibReturnsPart() int const &f_Offset() const { CItem const *p = this; return (p + 1)->m_X; } // W (not reported by 7621b778fe18): a local naming the object, offset
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'f_Offset' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may no{{.*}}
	DMibReturnsPart() int const &f_This() const { return this[1].m_X; } // W (not reported by 7621b778fe18): this indexed
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'f_This' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not {{.*}}
	DMibReturnsPart() int const &f_ThisOffset() const { return (this + 1)->m_X; } // W (not reported by 7621b778fe18): this offset
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'f_ThisOffset' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here ma{{.*}}
	DMibReturnsPart() int const &f_Element() const { return m_Arr[1]; } // C: an element of a member array
	DMibReturnsPart() int const *f_ElementPointer() const { int const *p = &m_Arr[0]; return p + 1; } // C: a pointer into a member array, offset
	DMibReturnsPart() int const &f_Plain() const { return this->m_X; } // C: the object itself
	int m_X = 0;
	int m_Arr[4] = {};
};
int const &fg_Parameter(DMibReturnsPart() CItem const &_Item) { CItem const *p = &_Item; return p[1].m_X; } // W (not reported by 7621b778fe18): a parameter's address, indexed
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'fg_Parameter' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here ma{{.*}}
int const &fg_ParameterOffset(DMibReturnsPart() CItem const &_Item) { return (&_Item + 1)->m_X; } // W (not reported by 7621b778fe18): a parameter's address, offset
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'fg_ParameterOffset' is declared to return a part of what it is given (DMibReturnsPart), but what it returns h{{.*}}
int const &fg_ParameterPlain(DMibReturnsPart() CItem const &_Item) { return _Item.m_X; } // C: the parameter itself
