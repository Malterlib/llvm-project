// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 353, stable-members findings 1 and 2. 1: every non-const use of M
// in a constructor that is dropped as a change passes on the value the
// expression produces, followed as a view: also a member function called on
// M through a pointer to member. 2: a local pointer or reference that names
// the object and is then stepped, indexed or offset names nothing, in the
// member and object forms of list E (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-concurrency.h"
namespace NR353V { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CBox
{
	NR353V::TCVector<int> &f_Values();
	NR353V::TCVector<int> const &f_ValuesConst() const;
	NR353V::TCVector<int> m_Values;
};
struct CApp : CActor
{
	CApp()
	{
		NR353V::TCVector<int> &(CBox::*pValues)() = &CBox::f_Values;
		mp_pLeak = &(mp_Box.*pValues)(); // W (not reported by 3fa7def7828b): through a pointer to member, the view leaves
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Box' is declared to change only while its object is made (DMibSetInConstructor), but is changed {{.*}}
		mp_pLeak = &mp_Box.f_Values(); // W: the direct call
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Box' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		NR353V::TCVector<int> const &(CBox::*pConst)() const = &CBox::f_ValuesConst;
		mp_pConstLeak = &(mp_Box.*pConst)(); // C: a const one
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Box' is declared to change only while its object is made (DMibSetInConstructor), but is changed {{.*}}
		(mp_Box.*pValues)(); // W (round 355): through a pointer to member, off the allow-list of changes while made
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Box' is declared to change only while its object is made (DMibSetInConstructor), but is changed {{.*}}
	}
	void f_Later()
	{
		NR353V::TCVector<int> &(CBox::*pValues)() = &CBox::f_Values;
		mp_pLeak = &(mp_Box.*pValues)(); // W: outside the constructor
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Box' is declared to change only while its object is made (DMibSetInConstructor), but is changed {{.*}}
	}
	DMibSetInConstructor CBox mp_Box;
	NR353V::TCVector<int> *mp_pLeak = nullptr;
	NR353V::TCVector<int> const *mp_pConstLeak = nullptr;
};
struct CH
{
	DMibReturnsPart(m_A) int const &f_Stepped() const { CH const *p = this; ++p; return p->m_A; } // W (not reported by 3fa7def7828b): stepped
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'f_Stepped' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may n{{.*}}
	DMibReturnsPart(m_A) int const &f_Offset() const { CH const *p = this; p += 1; return p->m_A; } // W (not reported by 3fa7def7828b): offset
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'f_Offset' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may no{{.*}}
	DMibReturnsPart(m_A) int const &f_Indexed() const { CH const *p = this; return p[1].m_A; } // W: indexed
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'f_Indexed' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may n{{.*}}
	DMibReturnsPart(m_A) int const &f_PostStepped() const { CH const *p = this; p++; return p->m_A; } // W (not reported by 3fa7def7828b): stepped after
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'f_PostStepped' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
	DMibReturnsPart(m_A) int const &f_Plain() const { CH const *p = this; return p->m_A; } // C: unchanged
	DMibReturnsPart(m_A) int const &f_Zero() const { CH const *p = this; return p[0].m_A; } // C in substance (index 0 is the object itself): the old engine reports its spelling; the new engine, the default since Assignment 39, makes no step of index 0 (a spelling it normalizes, decided after Assignment 34)
	DMibReturnsPart(m_Values) int const *f_Element() const { int const *p = &m_Values[0]; ++p; return p; } // C: an element stepped in its array
	int m_A = 0;
	int m_Values[4] = {};
};
