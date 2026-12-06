// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CRange'}}" -- -I %S/Inputs
// CRange is declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// Round 319 review finding P1-32 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_N = 0; };
struct CArrowIterator
{
	CEntry const &operator * () const;
	CEntry *operator -> () const;
	CArrowIterator &operator ++ ();
};
struct CSubIterator
{
	int const &operator * () const;
	int &operator [] (int) const;
};
struct CRemoveIterator
{
	int const &operator * () const;
	void f_Remove();
	CRemoveIterator &operator ++ ();
};
struct CConstIterator
{
	CEntry const &operator * () const;
	CEntry const *operator -> () const;
	int const &operator [] (int) const;
	CConstIterator &operator ++ ();
};
struct CRange
{
	CArrowIterator f_Arrow();
	CConstIterator f_Arrow() const;
	CSubIterator f_Sub();
	CConstIterator f_Sub() const;
	CRemoveIterator f_Rem();
	CConstIterator f_Rem() const;
};
struct CA : CActor
{
	void f_Arrow()
	{
		auto i = mp_Range.f_Arrow();
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		i->m_N = 5; // W
	}
	void f_Sub()
	{
		auto i = mp_Range.f_Sub();
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		i[0] = 42; // W
	}
	void f_Rem()
	{
		auto i = mp_Range.f_Rem();
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		i.f_Remove(); // W
	}
	int f_ReadRem()
	{
		auto i = mp_Range.f_Rem();
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		return *i; // C
	}
	int f_ReadArrow()
	{
		auto i = mp_Range.f_Arrow();
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		return i->m_N; // C
	}
	DMibSetInConstructor CRange mp_Range;
};
