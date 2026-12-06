// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CRange'}}" -- -I %S/Inputs
// CRange is declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// Round 319 review finding P1-33 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CWriteBase { int &operator * () const; };
struct CReadBase { int const &operator * () const; };
struct CIteratorWR : CWriteBase, CReadBase {};
struct CIteratorRW : CReadBase, CWriteBase {};
struct CConstIterator { int const &operator * () const; };
struct CRange
{
	CIteratorWR f_WR();
	CConstIterator f_WR() const;
	CIteratorRW f_RW();
	CConstIterator f_RW() const;
};
void fg_Mutate(CIteratorWR _It);
void fg_Mutate(CIteratorRW _It);
struct CA : CActor
{
	void f_WR()
	{
		auto it = mp_Range.f_WR();
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		it.CWriteBase::operator*() = 2; // W
	}
	void f_RW()
	{
		auto it = mp_Range.f_RW();
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		it.CWriteBase::operator*() = 2; // W
	}
	void f_PassWR()
	{
		fg_Mutate(mp_Range.f_WR()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}
	void f_PassRW()
	{
		fg_Mutate(mp_Range.f_RW()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}
	DMibSetInConstructor CRange mp_Range;
};
