// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A pointer to a function is code with static storage duration, never a view of an object: returning one read from what a
// parameter given by pointer to const designates (a function object's vtable) is no return of the argument. A pointer to data
// read the same way still is. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using FType = int (int);
struct CCalls
{
	FType *m_apFunctions[4];
	template <int t_i> FType *f_GetFunction() const { return m_apFunctions[t_i]; }
	int const *f_GetData() const { return &m_Data; }
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'f_GetData' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	int m_Data;
};
struct CVTable { CCalls m_Calls; };
struct CBitPointer { CVTable const *mp_p; CVTable const *operator -> () const { return mp_p; } };
struct CFunctionBase { CBitPointer mp_pVTable; };
auto fg_Get(CFunctionBase const *_pThis) -> FType * { return _pThis->mp_pVTable->m_Calls.template f_GetFunction<1>(); } // C: a function pointer
auto fg_GetData(CFunctionBase const *_pThis) -> int const * { return _pThis->mp_pVTable->m_Calls.f_GetData(); } // W: a pointer into what the argument designates
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_pThis' is given by pointer to const, which callers trust not to be kept beyond the {{.*}}
