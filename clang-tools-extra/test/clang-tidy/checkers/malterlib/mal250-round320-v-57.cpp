// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-57: braced record initializer checked by its elements. (lines marked // W must warn, // C must stay clean)
#pragma once
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Client = 0; };
namespace NE
{
	template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); T *f_Get() { return fg_ModelResult<T *>(*this); } T &operator [] (int); };
	template <typename T> struct TCFree { T *f_Pop(); void f_InsertLast(T *_p); };
	template <typename T> struct TCIndex { T &operator [] (int); T &f_Get(int) { return fg_ModelResult<T &>(*this); } void f_Insert(T const &); };
}
inline CEntry g_Foreign;
template <class T> struct TCAgg { using value_type = T *; T *m_p; };
template <class T> struct TCAggDefault { using value_type = T *; T *m_p = &g_Foreign; };
struct CState : CPhaseActor
{
	void fp_Take(DMibActorEntriesOf(mp_Pool) TCAgg<CEntry> _Index);
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_Index' is declared to hold entries of 'mp_Pool' (DMibActor{{.*}}
	void f_X()
	{
		fp_Take({mp_Pool.f_Get()}); // C
		fp_Take({nullptr}); // C
		fp_Take({}); // C
		fp_Take({&g_Foreign}); // C (round 321 rewrite: the by-value parameter is a misuse, reported at it and credited nowhere)
	}
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCAgg<CEntry> mp_Empty{}; // C
	DMibActorEntriesOf(mp_Pool) TCAgg<CEntry> mp_FromPool{mp_Pool.f_Get()}; // C (reported by 71f421aa469d; round 331: a brace construction of an aggregate is judged like the constructor form)
	DMibActorEntriesOf(mp_Pool) TCAgg<CEntry> mp_Foreign{&g_Foreign}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'mp_Foreign' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it {{.*}}
	DMibActorEntriesOf(mp_Pool) TCAggDefault<CEntry> mp_DefaultForeign{}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'mp_DefaultForeign' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
};
