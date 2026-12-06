// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Audit of the differential, regression C: a handle's member function is
// judged by what it GIVES, not by its own constness. Malterlib's vector
// iterator converts to a pointer by `operator t_CIteratorData *() const`,
// a non-const view of what it points into, followed (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
namespace NAuditH
{
	template <typename t_CIteratorData>
	struct TCVectorIterator
	{
		operator t_CIteratorData * () const;
	};
	template <typename t_CValue>
	struct TCVector
	{
		TCVectorIterator<t_CValue> f_GetIterator();
		TCVectorIterator<t_CValue const> f_GetIterator() const;
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CValue &operator [] (unsigned long _Index);
	};
}
struct CApp : CActor
{
	void f_WriteThroughConversion() { auto i = mp_Fixed.f_GetIterator(); *i = 3; } // W (not reported by f9e5b751093e): written through the conversion of a handle local
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	void f_WriteThroughConversionPtr() { int *p = mp_Fixed.f_GetIterator(); *p = 3; } // W (not reported by f9e5b751093e): the conversion's pointer in a local
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_WriteDirect() { *mp_Fixed.f_GetIterator() = 3; } // W (not reported by f9e5b751093e): written through the conversion of the accessor's result
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	int f_Read() { auto i = mp_Fixed.f_GetIterator(); return *i; } // C: read through the conversion
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	int f_ReadConstView() { int const *p = mp_Fixed.f_GetIterator(); return *p; } // C: converted to a pointer to const
	DMibSetInConstructor NAuditH::TCVector<int> mp_Fixed;
};
