// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Engine audit, lost line 360 b1:21: a folded reference to a static local
// that holds the address of a local reads what the static local holds
// (CONTRACTS.md §2.5.0).
#include "malterlib-actor-phase.h"
struct CPlain { int m_X = 0; int const *m_p = nullptr; };
inline CPlain g_Plain;
inline int g_Int;
void fg_Take(DMibStaticStorage int const *_p);
template <typename... tp_C> void fg_TakePack(DMibStaticStorage tp_C const *..._p);
struct CWithStatic { DMibStaticStorage int const *m_p = nullptr; };
struct CBox { CWithStatic m_In; };
void fg_1()
{
	int Local = 0;
	fg_TakePack<int, int>(&g_Int, &Local); // BAD 1 (pack)
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	CPlain const *pP = &g_Plain;
	fg_Take(&pP->m_X); // BAD 2: pP not annotated, but points to static... unproven ok
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	fg_Take(g_Plain.m_p); // BAD 3: unannotated pointer member of a static object
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	CBox Box{{&Local}}; // BAD 4 nested aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
	CBox Box2{CWithStatic{&Local}}; // BAD 5
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
	static int const *s_p = &Local;
	fg_Take(s_p); // BAD 6
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	int const *const &r = s_p;
	fg_Take(r); // BAD 7
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	fg_Take(*&s_p); // BAD 8
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
}
