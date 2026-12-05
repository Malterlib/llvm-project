// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 350, entries-of finding 2: a direct call written with operator
// syntax is a direct call, its callee reference not a pointer to the
// function: `*this << e`, `(*this)(e)`, `mp_Holder << e` are clean; given
// what isn't an entry they are still reported (lines marked // W must warn,
// // C must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);

struct CEntry { int m_Value = 0; };
inline CEntry g_Foreign;
template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst() { return fg_ModelResult<T *>(*this); } };

struct CHolder
{
	CHolder() = default;
	CHolder(CHolder const &) = delete;
	CHolder(CHolder &&) = delete;
	CHolder &operator = (CHolder const &) = delete;
	CHolder &operator = (CHolder &&) = delete;
	CHolder &operator << (DMibActorEntriesOf(mp_Pool) CEntry *_p);
	void operator () (DMibActorEntriesOf(mp_Pool) CEntry *_p);
	CEntry *operator [] (DMibActorEntriesOf(mp_Pool) CEntry *_p);
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
	void f_Self()
	{
		*this << mp_Pool.f_GetFirst(); // C (reported by bfd9062ece88)
		(*this)(mp_Pool.f_GetFirst()); // C (reported by bfd9062ece88)
		(void)(*this)[mp_Pool.f_GetFirst()]; // C (reported by bfd9062ece88)
		this->operator << (mp_Pool.f_GetFirst()); // C
		*this << &g_Foreign; // W not an entry
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
		(*this)(&g_Foreign); // W not an entry
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
	}
};
struct CApp : CPhaseActor
{
	void f_Probes()
	{
		mp_Holder << mp_Holder.mp_Pool.f_GetFirst(); // C (reported by bfd9062ece88)
		mp_Holder(mp_Holder.mp_Pool.f_GetFirst()); // C (reported by bfd9062ece88)
		mp_Holder << &g_Foreign; // W not an entry
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
		mp_Holder(&g_Foreign); // W not an entry
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
	}
	CHolder mp_Holder;
};
