// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Engine audit, lost line 350 t6:24: after a loop on an annotated value,
// which ends on null, an annotated switch variable is given a plain pointer
// (CONTRACTS.md §2.5.0).
#include "malterlib-actor-phase.h"
struct CDescription { int m_Id = 0; };
inline constexpr CDescription gc_Description{1};
CDescription const *fg_Plain();
template <class T> T const *fg_PlainT();
struct CVec { CDescription const *const *begin() const; CDescription const *const *end() const; };
struct CS { DMibStaticStorage static CDescription const *s_p; DMibStaticStorage static CDescription const *s_p2; };
CDescription const *CS::s_p = fg_Plain(); // W? out-of-line definition
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 's_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
template <class T> DMibStaticStorage T const *g_pT = fg_PlainT<T>(); // W? on instantiation
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'g_pT<CDescription>' is declared to point to what has static storage duration (DMibStaticStorage), but what is give{{.*}}
struct CT { template <class T> DMibStaticStorage static inline T const *s_pT = fg_PlainT<T>(); };
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 's_pT<CDescription>' is declared to point to what has static storage duration (DMibStaticStorage), but what is give{{.*}}
void fg_Use()
{
	(void)g_pT<CDescription>;
	(void)CT::s_pT<CDescription>;
}
void fg_Range(CVec const &_Vec)
{
	for (DMibStaticStorage CDescription const *p : _Vec) // W?
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
		(void)p;
	if (DMibStaticStorage CDescription const *p = fg_Plain()) // W?
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
		(void)p;
	while (DMibStaticStorage CDescription const *p = fg_Plain()) // W?
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
		(void)p;
	switch (DMibStaticStorage CDescription const *p = fg_Plain(); 0) { default: (void)p; } // W?
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
}
