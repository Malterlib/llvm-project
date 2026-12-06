// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CRange'}}" -- -I %S/Inputs
// CRange is declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// Round 319 review finding P1-60 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
namespace std
{
	template <typename I> void advance(I &_It, long _N) { while (_N-- > 0) ++_It; }
	template <typename I> I next(I _It, long _N = 1) { std::advance(_It, _N); return _It; }
}
struct CIterator
{
	int &operator * () const;
	CIterator &operator ++ ();
};
CIterator operator + (CIterator _It, int _N) { ++_It; return _It; }
struct CConstIterator
{
	int const &operator * () const;
	CConstIterator &operator ++ ();
};
CConstIterator operator + (CConstIterator _It, int _N) { ++_It; return _It; }
struct CRange
{
	CIterator begin();
	CConstIterator begin() const;
};
struct CA : CActor
{
	int f_FreePlus()
	{
		auto i = mp_Range.begin();
		return *(i + 1); // C
	}
	int f_Advance()
	{
		auto i = mp_Range.begin();
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		std::advance(i, 1); // W (round 321 rewrite: A5: a handle given to a parameter is not a listed use)
		return *i;
	}
	int f_Next()
	{
		auto i = mp_Range.begin();
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		return *std::next(i); // W (round 321 rewrite: A5: a handle given to a parameter is not a listed use)
	}
	void f_WritePlus()
	{
		auto i = mp_Range.begin();
		*(i + 1) = 2; // W control
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Range' is declared to change only while its object is ma{{.*}}
	}
	DMibSetInConstructor CRange mp_Range;
};
