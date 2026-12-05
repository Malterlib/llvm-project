// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 338, entries-of finding 2: "before it has its value" is applied
// where an object path is formed: in a member initializer or a default
// member initializer, a path through a member declared at or after the
// member being initialized proves nothing (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
namespace NB
{
	template <typename T> struct TCPool
	{
		TCPool();
		T &f_InsertLast();
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		T const *f_GetFirst() const;
		T *begin();
		T *end();
	};
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		TCFree();
		TCFree(TCFree const &);
		using value_type = T;
		T *f_Pop();
		void f_InsertLast(T *_p);
	};
}
struct CLater : CPhaseActor
{
	CLater()
		: m_pFirst(mp_Pool.f_GetFirst()) // W (not reported by 4ee9b306f758) mp_Pool isn't made yet
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_pFirst' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is{{.*}}
		, mp_Free(mp_Free2) // W (not reported by 4ee9b306f758) mp_Free2 isn't made yet
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		, m_Loop(
			[&]
			{
				for (auto &Entry : mp_Pool)
					m_pLoop = &Entry; // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pLoop' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
				return 0;
			}()
		)
	{
	}
	DMibActorEntriesOf(mp_Pool) CEntry *m_pFirst = nullptr;
	DMibActorEntriesOf(mp_Pool) NB::TCFree<CEntry> mp_Free;
	int m_Loop = 0;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pLoop = nullptr;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pDefault = mp_Pool.f_GetFirst(); // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_pDefault' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
	DMibActorEntriesOf(mp_Pool) NB::TCFree<CEntry> mp_Free2;
	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
};
struct CEarlier : CPhaseActor
{
	CEarlier()
		: m_pFirst(mp_Pool.f_GetFirst()) // C
		, mp_Free(mp_Free2) // C
		, m_Loop(
			[&]
			{
				for (auto &Entry : mp_Pool)
					m_pLoop = &Entry; // C
				return 0;
			}()
		)
	{
		m_pLater = mp_Pool.f_GetFirst(); // C in the body every member has its value
	}
	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NB::TCFree<CEntry> mp_Free2;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pFirst = nullptr;
	DMibActorEntriesOf(mp_Pool) NB::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pLoop = nullptr;
	int m_Loop = 0;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pDefault = mp_Pool.f_GetFirst(); // C
	DMibActorEntriesOf(mp_Pool) CEntry *m_pLater = nullptr;
};
