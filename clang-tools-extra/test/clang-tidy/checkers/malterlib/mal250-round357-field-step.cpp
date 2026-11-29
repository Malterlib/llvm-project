// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 357, stable-members finding 1: the step into a field is ONE function
// for `.` and `->` (CFixedUses::field): the base's own class decides, the
// pointee's for `->`, so naming a declared owner's member is reported in
// both spellings (round 359: where it is named) (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
namespace NR357F { template <typename T> struct TCVector {
	TCVector(); TCVector(TCVector const &); TCVector(TCVector &&);
	TCVector &operator = (TCVector const &); TCVector &operator = (TCVector &&);
	T &operator [] (int); T const &operator [] (int) const; void f_Clear(); int f_Count() const; T *m_pData;
	T const *begin() const; T const *end() const; T *begin(); T *end();
}; }
template <typename T> using TCV = NR357F::TCVector<T>;
struct CA : CPhaseActor
{
	CA()
	{
		mp_pElem = (&mp_Values)->m_pData; // W (not reported by 37a5e3e01ef3): in a constructor, the internals leave into a member through `->`
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_Values' is declared to change only while its object is made (DMibSetInConstructor), bu{{.*}}
	}
	void f_Delete() { delete[] (&mp_Values)->m_pData; } // W (not reported by 37a5e3e01ef3): through `->` of a pointer to M
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_Values' is declared to change only while its object is made (DMibSetInConstructor), bu{{.*}}
	void f_DeleteLocal() { auto *pV = &mp_Values; delete[] pV->m_pData; } // W (not reported by 37a5e3e01ef3): through a local pointer to M
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'mp_Values' is declared to change only while its object is made (DMibSetInConstructor), bu{{.*}}
	void f_DeleteDot() { delete[] mp_Values.m_pData; } // W: control: through `.`
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_Values' is declared to change only while its object is made (DMibSetInConstructor), bu{{.*}}
	void f_Nested() { *mp_Outer.begin()->m_pData = 1; } // W (not reported by 37a5e3e01ef3): nested, through `->` of an element pointer
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Outer' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_NestedLocal() { auto *pOuter = mp_Outer.begin(); *pOuter->m_pData = 1; } // W (not reported by 37a5e3e01ef3): nested, through a local element pointer
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_Outer' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_NestedDot() { *mp_Outer[0].m_pData = 1; } // W: control: nested through `.`
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Outer' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_Read() { int Count = (&mp_Outer)->m_pData->f_Count(); (void)Count; } // W (decided round 359, not reported by f9e5b751093e): named through `->`, though only used const
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_Outer' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	DMibSetInConstructor TCV<int> mp_Values;
	DMibSetInConstructor TCV<TCV<int>> mp_Outer;
	int *mp_pElem = nullptr;
};
