// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 321 CREDIT shape C11 of DMibActorEntriesOf: what a collection whose annotation is a misuse gives isn't an entry (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
namespace NT
{
	template <class E> struct TCLinkedList { using value_type = E; E *f_GetFirst(); E &f_InsertLast() { return fg_ModelResult<E &>(*this); } };
	template <class E> struct DMibIntrusiveCollection TCFree { E *f_Pop(); void f_InsertLast(E *_p) {} };
}
// C11: what a collection misused as one of entries gives isn't an entry.
struct CMisused : CPhaseActor
{
	void f_Put()
	{
		mp_Free.f_InsertLast(&mp_Copy.f_InsertLast()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free.f_InsertLast(&mp_Pool.f_InsertLast()); // C
	}
	DMibActorEntries(Destroy) NT::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NT::TCLinkedList<CEntry> mp_Copy; // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'mp_Copy' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
	DMibActorEntriesOf(mp_Pool) NT::TCFree<CEntry> mp_Free;
};
