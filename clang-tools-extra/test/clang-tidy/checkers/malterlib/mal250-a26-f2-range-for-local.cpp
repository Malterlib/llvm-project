// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 26, F2 (the first audit of DMibActorEntriesOf): the loop
// variable of a range-for over a pointer-form collection, by value, is an
// ordinary local: credited as an entry only while its address is never taken
// and nothing but the loop's own initialization stores into it. Re-assigned
// in the body it is what it was assigned.
#include "malterlib-actor-phase.h"

struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
template <typename T> struct TCPool { T *f_GetFirst(); };
template <typename T> struct DMibIntrusiveCollection TCFree { using value_type = T; void f_InsertLast(T *_p); };
template <typename T> struct TCPointers
{
	using value_type = T *;
	struct CIterator { T *&operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
	CIterator begin();
	CIterator end();
};
bool fg_B();

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) TCPointers<CEntry> mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	void fp_Take(DMibActorEntriesOf(mp_Pool) CEntry *_p);
	DMibActorEntriesOf(mp_Pool) CEntry *fp_Last(CEntry *_pOther)
	{
		for (CEntry *p : mp_Ptrs)
		{
			p = _pOther;
			return p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'fp_Last' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may{{.*}}
		}
		return nullptr;
	}
	void f(CEntry *_p, CApp &_O)
	{
		for (CEntry *p : mp_Ptrs)
		{
			p = &g_Foreign;
			mp_Free.f_InsertLast(p); // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		}
		for (CEntry *p : mp_Ptrs)
		{
			if (fg_B())
				p = _O.mp_pCur;
			fp_Take(p); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not b{{.*}}
		}
		for (CEntry *p : mp_Ptrs)
		{
			CEntry **pp = &p;
			*pp = _p;
			mp_pCur = p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may no{{.*}}
		}
		for (auto *p : mp_Ptrs)
		{
			[&] { p = _p; }();
			mp_pCur = p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may no{{.*}}
		}
		for (CEntry *p : mp_Ptrs)
			mp_pCur = p; // C
		for (CEntry *const p : mp_Ptrs)
			mp_pCur = p; // C
	}
};
