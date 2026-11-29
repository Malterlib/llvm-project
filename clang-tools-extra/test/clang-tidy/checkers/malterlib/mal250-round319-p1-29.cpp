// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CDef'}}" -- -I %S/Inputs
// CDef is declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// Round 319 review finding P1-29 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CRef
{
	void f_Set() & { m_N = 1; }
	void f_Set() const && {}
	int m_N = 0;
};
struct CVol
{
	void f_Set() volatile { }
	void f_Set() const {}
	int m_N = 0;
};
template <bool t_bEnabled>
struct TCBox
{
	void f_Mutate() requires t_bEnabled { m_N = 1; }
	void f_Mutate() const requires (!t_bEnabled) {}
	int m_N = 0;
};
template <typename T>
struct TCBox2
{
	void f_Mutate() { m_N = 1; }
	void f_Mutate() const requires (sizeof(T) == 0) {}
	int m_N = 0;
};
struct CDef
{
	void f(int = 0) { m_N = 1; }
	void f(int) const {}
	int m_N = 0;
};
struct CA : CActor
{
	void f_Arrow()
	{
		mp_aRef->f_Set();          // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_aRef' is declared to change only while its object is mad{{.*}}
		(mp_aRef + 1)->f_Set();    // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_aRef' is declared to change only while its object is mad{{.*}}
		(&mp_Ref)->f_Set();        // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Ref' is declared to change only while its object is made{{.*}}
		mp_aRef[0].f_Set();        // W control
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_aRef' is declared to change only while its object is mad{{.*}}
	}
	void f_Volatile()
	{
		mp_Vol.f_Set();            // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Vol' is declared to change only while its object is made{{.*}}
	}
	void f_Constraint()
	{
		mp_Box.f_Mutate();         // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
		mp_Box2.f_Mutate();        // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Box2' is declared to change only while its object is mad{{.*}}
	}
	void f_Default()
	{
		mp_Def.f();                // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Def' is declared to change only while its object is made{{.*}}
		mp_Def.f(1);               // W (audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Def' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	}
	DMibSetInConstructor CRef mp_aRef[2];
	DMibSetInConstructor CRef mp_Ref;
	DMibSetInConstructor CVol volatile mp_Vol;
	DMibSetInConstructor TCBox<true> mp_Box;
	DMibSetInConstructor TCBox2<int> mp_Box2;
	DMibSetInConstructor CDef mp_Def;
};
