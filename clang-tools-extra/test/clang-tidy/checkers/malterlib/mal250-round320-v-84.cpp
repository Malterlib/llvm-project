// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-84: a doubly annotated parameter or field checks both contracts. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CE { int m_N; };
template <class T> struct TCPoolList { T *f_GetFirst() { return fg_ModelResult<T *>(*this); } T &operator [] (int); };
struct CA : CPhaseActor
{
	DMibActorEntries(Destroy) TCPoolList<CE> mp_Pool;
	DMibStaticStorage DMibActorEntriesOf(mp_Pool) CE *m_p;
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initializer{{.*}}
	CA() : m_p(mp_Pool.f_GetFirst()) {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
	void fp_Take(DMibStaticStorage DMibActorEntriesOf(mp_Pool) CE *_p);
	void fp_OnlyStatic(DMibStaticStorage CE *_p);
	void f_Run()
	{
		fp_Take(&mp_Pool[0]); // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duratio{{.*}}
		fp_Take(mp_Pool.f_GetFirst()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duratio{{.*}}
		fp_OnlyStatic(mp_Pool.f_GetFirst()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	}
};
