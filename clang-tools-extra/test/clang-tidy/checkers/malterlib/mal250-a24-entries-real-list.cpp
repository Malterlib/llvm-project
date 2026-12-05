// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 25: the shapes of the real intrusive list and of the real pool's
// entry. The real TCDLinkList declares its inserts in its base
// (TCDLinkListAggregate), with overloads for another list, a pointer and a
// reference to the element; the real CPostgresConnectionPoolEntry holds an
// actor handle, whose class has a call operator. An element given to a
// pointer or reference to the element type is judged as an element, whatever
// its class holds (it was refused as a callable).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);

struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; TCActor<CActor> m_Client; };

template <typename T> struct TCPool
{
	T &f_InsertLast() { return fg_ModelResult<T &>(*this); }
	T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
};
template <typename T> struct TCListAggregate
{
	void f_InsertLast(TCListAggregate &_Other) {}
	void f_InsertLast(T *_p) {}
	void f_InsertLast(T &_r) {}
};
template <typename T> struct DMibIntrusiveCollection TCList final : TCListAggregate<T>
{
};

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCList<CEntry> mp_Free;

	void f(DMibActorEntriesOf(mp_Pool) CEntry *_pGiven, CEntry *_pUnknown)
	{
		mp_Free.f_InsertLast(mp_Pool.f_InsertLast()); // C
		mp_Free.f_InsertLast(*mp_Pool.f_GetFirst()); // C
		mp_Free.f_InsertLast(*_pGiven); // C
		mp_Free.f_InsertLast(mp_Pool.f_GetFirst()); // C
		mp_Free.f_InsertLast(*_pUnknown); // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		CEntry Local;
		mp_Free.f_InsertLast(Local); // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
	}
};
