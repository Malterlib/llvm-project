// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CAuditOwner'}}" -- -I %S/Inputs
// CAuditOwner is declared a node-stable container, a declared owner.

// Audit of the differential, regression D: the const-twin allowance of A3
// and A4 is for ACCESSORS. A non-const overload with a const twin is
// accepted only when it gives a view (a pointer, a reference or a handle),
// then followed; one that gives no view (void, a value) is a change, twin
// or not, as no body is read (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
struct CAuditOwner
{
	void f(int = 0) { m_N = 1; }
	void f(int) const {}
	int f_Count() { return m_N; }
	int f_Count() const { return m_N; }
	int &f_Get() { return m_N; }
	int const &f_Get() const { return m_N; }
	int m_N = 0;
};
struct CApp : CActor
{
	void f_Call() { mp_Def.f(1); } // W (not reported by f9e5b751093e): a twin call that gives no view
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Def' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	int f_Value() { return mp_Def.f_Count(); } // W (not reported by f9e5b751093e): a twin call that gives a value, its body not read
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Def' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	int f_Accessor() { return mp_Def.f_Get(); } // C: an accessor twin, its view only read
	void f_AccessorWritten() { mp_Def.f_Get() = 2; } // W: an accessor twin, written through its view
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_Def' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	DMibSetInConstructor CAuditOwner mp_Def;
};
