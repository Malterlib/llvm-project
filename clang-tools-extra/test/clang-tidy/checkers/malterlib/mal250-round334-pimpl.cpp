// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Round 334, entries-of finding 1: the pimpl path is formed through an
// owner's operator -> or operator * whether const or not (lines marked // W
// must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_Link; };
inline CEntry g_Foreign;
namespace N14
{
	template <typename T> struct TCLinkedList { T &f_InsertLast(); T *f_GetFirst() { return fg_ModelResult<T *>(*this); } };
	template <typename T> struct TCFree { T *f_GetFirst() { return fg_ModelResult<T *>(*this); } T const *f_GetFirst() const; void f_InsertLast(T *_p); };
}
template <typename t_CType>
struct TCRound57Unique
{
	t_CType *operator->() const;
	t_CType &operator*() const;
};
template <typename t_CType>
struct TCRound62Owner
{
	t_CType *operator->();
	t_CType &operator*();
};
struct CInternal
{
	CInternal() = default;
	CInternal(CInternal const &) = delete;
	CInternal(CInternal &&) = delete;
	CInternal &operator = (CInternal const &) = delete;
	CInternal &operator = (CInternal &&) = delete;
	DMibActorEntries(Destroy) N14::TCLinkedList<CEntry> m_Pool;
	DMibActorEntriesOf(m_Pool) CEntry *m_pCurrent = nullptr;
};
struct CBackend : CPhaseActor
{
	void f_Put()
	{
		mp_pConst->m_pCurrent = mp_pConst->m_Pool.f_GetFirst(); // C (reported by 026fb01c1dce) a const operator ->
		mp_pNonConst->m_pCurrent = mp_pNonConst->m_Pool.f_GetFirst(); // C
		mp_pRaw->m_pCurrent = mp_pRaw->m_Pool.f_GetFirst(); // C
		(*mp_pRaw).m_pCurrent = (*mp_pRaw).m_Pool.f_GetFirst(); // C
		(*mp_pNonConst).m_pCurrent = (*mp_pNonConst).m_Pool.f_GetFirst(); // C
		mp_pRaw->m_pCurrent = &g_Foreign; // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_pCurrent' is declared to point to an entry of 'm_Pool' (DMibActorEntriesOf), but what i{{.*}}
		(*mp_pConst).m_pCurrent = (*mp_pConst).m_Pool.f_GetFirst(); // C (reported by 026fb01c1dce) a const operator *
	}
	TCRound57Unique<CInternal> mp_pConst;
	TCRound62Owner<CInternal> mp_pNonConst;
	CInternal *mp_pRaw = nullptr;
};
