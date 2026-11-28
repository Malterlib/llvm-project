// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CRange'}}" -- -I %S/Inputs
// CRange is declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// A handle to the data recognised by what it is (it can be dereferenced), not by its name: a write through it is a change, moving it on is a read (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CIt
{
	int &operator * () const;
	CIt &operator ++ ();
	CIt &operator += (int);
	CIt operator ++ (int);
};
struct CConstIt
{
	int const &operator * () const;
	CConstIt &operator ++ ();
	CConstIt &operator += (int);
	CConstIt operator ++ (int);
};
struct CRange
{
	CIt begin();
	CConstIt begin() const;
};
struct CA : CActor
{
	void f_Control()
	{
		auto i = mp_Range.begin();
		*i = 1; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Range' is declared to change only while its object is ma{{.*}}
	}
	void f_Pre()
	{
		auto i = mp_Range.begin();
		*++i = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Range' is declared to change only while its object is ma{{.*}}
	}
	void f_PlusEq()
	{
		auto i = mp_Range.begin();
		*(i += 1) = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Range' is declared to change only while its object is ma{{.*}}
	}
	void f_Post()
	{
		auto i = mp_Range.begin();
		*i++ = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Range' is declared to change only while its object is ma{{.*}}
	}
	void f_Sep()
	{
		auto i = mp_Range.begin();
		++i;
		*i = 7; // W control2
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Range' is declared to change only while its object is ma{{.*}}
	}
	int f_Read()
	{
		auto i = mp_Range.begin();
		++i;
		return *++i; // C read
	}
	DMibSetInConstructor CRange mp_Range;
};
