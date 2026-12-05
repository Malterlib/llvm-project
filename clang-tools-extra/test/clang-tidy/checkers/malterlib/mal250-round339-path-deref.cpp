// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 339, entries-of finding 2: "before it has its value" on a path
// looks at the path's first step whatever it is, a member named or one
// dereferenced (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
namespace NB
{
	template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst() { return fg_ModelResult<T *>(*this); } };
	template <typename T> struct DMibIntrusiveCollection TCFree { using value_type = T; T *f_Pop(); void f_InsertLast(T *_p); };
}
struct CInternal
{
	CInternal() = default;
	CInternal(CInternal const &) = delete;
	CInternal &operator = (CInternal const &) = delete;
	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NB::TCFree<CEntry> mp_Free;
};
struct CLater : CPhaseActor
{
	CLater() : m_Y((mp_pInternal->mp_Free.f_InsertLast(mp_pInternal->mp_Pool.f_GetFirst()), 0)) {} // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
	int m_Y = 0;
	CInternal *mp_pInternal = nullptr;
};
struct CEarlier : CPhaseActor
{
	CEarlier() : m_Y((mp_pInternal->mp_Free.f_InsertLast(mp_pInternal->mp_Pool.f_GetFirst()), 0)) {} // C
	CInternal *mp_pInternal = nullptr;
	int m_Y = 0;
};
