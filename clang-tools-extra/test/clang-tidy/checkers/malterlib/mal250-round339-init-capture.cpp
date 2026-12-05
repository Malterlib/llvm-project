// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 339, static-storage finding 1: a by-reference init capture is a local
// reference like any other, on exactly its path: a reference to a slot is
// judged by the slot's values at the use, one to plain data by its
// initializer (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CD { int m_Id = 0; };
inline CD g_D;
void fg_Need(DMibStaticStorage CD const *_p);
void fg_NeedReference(DMibStaticStorage CD const &_D);
struct COp { DMibStaticStorage CD const *m_p = nullptr; };
void fg_Assigned()
{
	CD Local;
	CD const *p = &g_D;
	[&r = p, &Local] { r = &Local; fg_Need(r); }(); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
}
void fg_Argument()
{
	CD Local;
	CD const *p = &g_D;
	[&r = p](CD const *) { fg_Need(r); }(p = &Local); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
}
void fg_Comma(COp &_Op)
{
	CD Local;
	CD const *p = &g_D;
	[&r = p, &_Op](int) { _Op.m_p = r; }((p = &Local, 0)); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but wh{{.*}}
}
void fg_PlainData()
{
	[&r = g_D] { fg_Need(&r); fg_NeedReference(r); }(); // C
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: '_D' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
}
void fg_Unchanged()
{
	CD const *p = &g_D;
	CD const *const q = p;
	[&r = q] { fg_Need(r); }(); // C a reference to a const slot nothing changes
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
}
struct CEntry { int m_Value = 0; };
inline CEntry g_Foreign;
namespace NB { template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst() { return fg_ModelResult<T *>(*this); } }; }
struct CApp : CPhaseActor
{
	void f_Entries()
	{
		CEntry *pEntry = mp_Pool.f_GetFirst();
		[&r = pEntry, this] { r = &g_Foreign; m_pCurrent = r; }(); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
	}
	void f_EntriesArgument()
	{
		CEntry *pEntry = mp_Pool.f_GetFirst();
		[&r = pEntry, this](int) { m_pCurrent = r; }((pEntry = &g_Foreign, 0)); // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
	}
	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
