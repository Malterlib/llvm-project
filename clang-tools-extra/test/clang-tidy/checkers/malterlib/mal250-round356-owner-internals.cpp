// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 356, stable-members finding 2: the loaded value of a pointer member
// of a declared owner on M's path (the owner's internals) is a view of what
// M owns, with the pointee's constness, followed like the result of the
// owner's own accessor (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
namespace NR356O { template <typename T> struct TCVector {
	TCVector(); TCVector(TCVector const &); TCVector(TCVector &&);
	TCVector &operator = (TCVector const &); TCVector &operator = (TCVector &&);
	T &operator [] (int); T const &operator [] (int) const; void f_Clear(); int f_Count() const; T *m_pData; T const *m_pConstData;
}; }
template <typename T> using TCV = NR356O::TCVector<T>;
struct CA : CPhaseActor
{
	void f_Change() { mp_Outer.m_pData->f_Clear(); } // W (not reported by 7621b778fe18): what the owner's pointer member points to, changed
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Outer' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
	void f_Element() { mp_Outer[0].f_Clear(); } // W: control: through the owner's accessor
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Outer' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
	void f_Write() { *mp_Values.m_pData = 1; } // W (not reported by 7621b778fe18): an element written through the internals
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Values' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in{{.*}}
	void f_Read() { int Count = mp_Outer.m_pData->f_Count(); (void)Count; } // C: a const use
	void f_ReadConst() { int Value = *mp_Values.m_pConstData; (void)Value; } // C: through a pointer to const
	void f_Copy() { int *p = mp_Values.m_pData; (void)p; } // W (not reported by 7621b778fe18): copied into a local
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'mp_Values' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in{{.*}}
	void f_CopyAccessor() { int *p = &mp_Values[0]; (void)p; } // W: control: what the accessor gives, copied into a local
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_Values' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in{{.*}}
	DMibSetInConstructor TCV<int> mp_Values;
	DMibSetInConstructor TCV<TCV<int>> mp_Outer;
};
