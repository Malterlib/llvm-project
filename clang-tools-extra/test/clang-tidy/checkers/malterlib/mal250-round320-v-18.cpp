// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CBox'}}" -- -I %S/Inputs
// CBox is declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// Round 320 review finding R320-18: an uncallable or ambiguous const twin. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CBox
{
	void f_Set(int);
	template <class T> requires false void f_Set(T) const;
	int &f_Get();
	int const &f_Get() const;
	int const &f_Get(int = 0) const;
	void f_Plain(int);
	void f_Plain(int) const;
};
void fg_Free(int &);
template <class T> requires false void fg_Free(T const &);
struct CA : CActor
{
	void f_X()
	{
		mp_Box.f_Set(1); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
		mp_Box.f_Get() = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
		fg_Free(mp_I); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_I' is declared to change only while its object is made ({{.*}}
		mp_Box.f_Plain(1); // W (audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Box' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	}
	DMibSetInConstructor CBox mp_Box;
	DMibSetInConstructor int mp_I = 0;
};
struct CB : CActor
{
	int f_Y() { return mp_Box.f_Get(); } // W (const twin ambiguous: f_Get() const vs f_Get(int = 0) const)
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
	void f_Z() { mp_Box.f_Set(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
	DMibSetInConstructor CBox mp_Box;
};
