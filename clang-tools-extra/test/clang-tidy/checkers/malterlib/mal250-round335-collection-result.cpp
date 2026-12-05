// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 335, entries-of finding 2: a collection-shaped function result
// annotated DMibActorEntriesOf is a misuse at the declaration, and its
// returns aren't reported (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_Link; };
namespace NR335
{
	template <typename T> struct TCLinkedList { T *f_GetFirst() { return fg_ModelResult<T *>(*this); } };
	template <typename T> struct TCIndex { using value_type = T *; T *&operator [] (int); };
}
struct CState : CPhaseActor
{
	DMibActorEntriesOf(mp_Pool) NR335::TCIndex<CEntry> f_Snapshot() // W (not reported by 023bd083b264)
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'f_Snapshot' is declared to give entries of 'mp_Pool' (DMibActorEntriesOf), but its result{{.*}}
	{
		return {}; // C (reported by 023bd083b264)
	}
	DMibActorEntriesOf(mp_Pool) CEntry *f_First() { return mp_Pool.f_GetFirst(); } // C
	DMibActorEntries(Destroy) NR335::TCLinkedList<CEntry> mp_Pool;
};
