// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A reference member of the by-value result of a call declared DMibReturnsPart() (a result struct that refers into the
// object's own arrays) designates a part when every source the call is declared to give a part of is one: the declaration says
// the result holds parts of what it is given. A call not declared so, or one called on another object, gives none. W:
// reported, C: clean.
#include "malterlib-actor-phase.h"
struct CResult
{
	int &m_Value;
	bool m_bFound;
};
struct CMap
{
	DMibReturnsPart() CResult operator () (int _Key) { return {mp_Values[_Key], true}; } // C: refers into its own array
	CResult f_FindUndeclared(int _Key) { return {mp_Values[_Key], true}; }
	DMibReturnsPart() int &operator [] (int _Key) { return operator () (_Key).m_Value; } // C: the member of a result declared to hold parts
	DMibReturnsPart() int &f_Undeclared(int _Key) { return f_FindUndeclared(_Key).m_Value; } // W: nothing says what the result refers to
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'f_Undeclared' is declared to return a part of what it is given (DMibReturnsPart), bu{{.*}}
	DMibReturnsPart() int &f_Foreign(CMap &_Other, int _Key) { return _Other(_Key).m_Value; } // W: a part of another object
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'f_Foreign' is declared to return a part of what it is given (DMibReturnsPart), but w{{.*}}
	int mp_Values[4];
};
int *fg_Part(CMap &o_Map) { return &o_Map[1]; } // C
