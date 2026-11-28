// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CRange'}}" -- -I %S/Inputs
// CRange is declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// Round 319 review finding P1-31 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CIterator
{
	int &operator * () const;
	CIterator &operator ++ ();
	CIterator &operator += (int);
	CIterator operator ++ (int);
};
struct CConstIterator
{
	int const &operator * () const;
	CConstIterator &operator ++ ();
	CConstIterator &operator += (int);
	CConstIterator operator ++ (int);
};
struct CRange
{
	CIterator begin();
	CConstIterator begin() const;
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
