// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 354, stable-members finding 2: an element-wise copy of an array
// (ArrayInitLoopExpr: a structured binding by value, a capture by copy) is
// the copy of one element, judged by the element class's copy constructor
// as the copy of a single member is (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
struct CWeird
{
	CWeird();
	CWeird(CWeird &_Other); // takes from its source
	int m_Value;
};
struct COrdinary
{
	int m_Value = 0;
};
struct CApp : CPhaseActor
{
	void f_Bind()
	{
		auto [a, b] = mp_Arr; // W (not reported by 26f5f16ff3ef): a structured binding by value
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Arr' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f{{.*}}
		(void)a;
	}
	void f_Capture()
	{
		auto &rArr = mp_Arr;
		[rArr] {}(); // W (not reported by 26f5f16ff3ef): a capture by copy
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Arr' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f{{.*}}
	}
	void f_Nested()
	{
		auto [a, b] = mp_Nested; // W (not reported by 26f5f16ff3ef): an array of arrays
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Nested' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in{{.*}}
		(void)a;
	}
	void f_One()
	{
		CWeird Copy = mp_One; // W: the copy of a single member
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_One' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f{{.*}}
	}
	void f_Ordinary()
	{
		auto [a, b] = mp_Plain; // C: an ordinary element class
		auto &rPlain = mp_Plain;
		[rPlain] {}(); // C: captured by copy, an ordinary element class
		auto [c, d] = mp_Numbers; // C: numbers
		(void)a;
		(void)c;
	}
	DMibSetInConstructor CWeird mp_Arr[2];
	DMibSetInConstructor CWeird mp_Nested[2][2];
	DMibSetInConstructor CWeird mp_One;
	DMibSetInConstructor COrdinary mp_Plain[2];
	DMibSetInConstructor int mp_Numbers[2] = {};
};
