// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 325, stable findings 5 and 6 (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; };
namespace NR325
{
	template <typename t_CValue>
	struct TCVector
	{
		struct CIterator
		{
			t_CValue &operator * () const;
			t_CValue *operator -> () const;
			bool operator != (CIterator const &) const;
			CIterator &operator ++ ();
		};
		CIterator begin();
		CIterator end();
		struct CConstIterator
		{
			t_CValue const &operator * () const;
			bool operator != (CConstIterator const &) const;
			CConstIterator &operator ++ ();
		};
		CConstIterator begin() const;
		CConstIterator end() const;
	};
	// Not a declared owner, with const twins.
	struct CCow
	{
		TCVector<CEntry>::CIterator begin();
		TCVector<CEntry>::CIterator end();
		TCVector<CEntry>::CConstIterator begin() const;
		TCVector<CEntry>::CConstIterator end() const;
	};
}
inline NR325::TCVector<int> g_Other;

// 5: E, an iterator or a pointer returned from a tracked local, and `*` of
// an owner's iterator.
int &fg_Deref(DMibReturnsPart() NR325::TCVector<int> &_Values) { return *_Values.begin(); } // C (reported by 089697b9a0c8)
NR325::TCVector<int>::CIterator fg_LocalIterator(DMibReturnsPart() NR325::TCVector<int> &_Values)
{
	auto It = _Values.begin();
	return It; // C (reported by 089697b9a0c8)
}
int *fg_LocalPointer(DMibReturnsPart() NR325::TCVector<int> &_Values)
{
	int *p = &*_Values.begin();
	return p; // C (reported by 089697b9a0c8)
}
int &fg_Foreign(DMibReturnsPart() NR325::TCVector<int> &_Values) { return *g_Other.begin(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'fg_Foreign' is declared to return a part of what it is given (D{{.*}}

// 6: A6, a range-for reads only over a declared owner or an array; over
// anything else its begin and end are judged by A3.
struct CRanges : CPhaseActor
{
	void f_Loops()
	{
		for (int Value : mp_Owned) // C a declared owner
			(void)Value;
		for (CEntry Value : mp_Cow) // W (not reported by 089697b9a0c8) as `mp_Cow.begin()`
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Cow' is declared to change only while its object is made{{.*}}
			(void)Value;
		int Sum = mp_Cow.begin()->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Cow' is declared to change only while its object is made{{.*}}
		(void)Sum;
	}
	DMibSetInConstructor NR325::TCVector<int> mp_Owned;
	DMibSetInConstructor NR325::CCow mp_Cow;
};
