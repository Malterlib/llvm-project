// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=BOTH %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs -fblocks

// Assignment 24: what the transport generator found for DMibActorEntriesOf
// under the new engine (each reported by the old engine).
// (1) The reference to a slot a call of an annotated collection gives, with
// its address taken and dereferenced again (`*&`): only loaded or assigned;
// made const there (bound to a reference to const, given to a parameter that
// is one) a `const_cast` of it could change the slot unseen, and the old
// engine reports the address. Bound or given directly it is made const.
// (2) An annotated collection made as the result object of a call whose
// callee has no declaration (a block's, a function pointer's).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);

struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
typedef CEntry *TV;

namespace NP
{
	template <typename T> struct TCPool
	{
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
	};
	template <typename T> struct DMibIntrusiveCollection TCIntrusive
	{
		using value_type = T;
		T *f_Pop();
		void f_InsertLast(T *_p);
		TCIntrusive() = default;
		TCIntrusive(T *_pFirst);
	};
	template <typename T> struct TCPointers
	{
		using value_type = T *;
		T *&f_Slot(int);
		T *const &f_Slot(int) const;
		void f_Insert(T *_p);
	};
}
typedef NP::TCIntrusive<CEntry> TIC;
inline CEntry g_Unused;

void fg_TakeSlotConst(TV const &_r);
void fg_TakePointerToConst(TV const *_p);

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NP::TCPointers<CEntry> mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) TIC mp_Free;

	void f_Slots()
	{
		CEntry Local;
		TV const &rDirect = mp_Ptrs.f_Slot(0); // C
		(void)rDirect;
		fg_TakeSlotConst(mp_Ptrs.f_Slot(0)); // C
		fg_TakePointerToConst(&mp_Ptrs.f_Slot(0)); // C
		TV const &rAgain = *&mp_Ptrs.f_Slot(0); // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:24: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
		*const_cast<TV *>(&rAgain) = &Local; // W (the cast removes const from what names no declaration: a view formed of what can't be told)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_pForeign' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:4: warning: 'mp_pForeign' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf){{.*}}
		fg_TakeSlotConst(*&mp_Ptrs.f_Slot(0)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:22: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
		TV const &rTwice = *&*&mp_Ptrs.f_Slot(0); // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:26: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
		(void)rTwice;
		*&mp_Ptrs.f_Slot(1) = mp_Pool.f_GetFirst(); // C (the old engine reports the address: a spelling the lowering normalizes)
		*&mp_Ptrs.f_Slot(1) = &Local; // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:25: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	}
};

struct CMade : CPhaseActor
{
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TIC m_Made;
	CMade(TIC &_Other)
		: m_Made(^{ return _Other; }()) // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_Made' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:12: warning: 'm_Made' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
	{
	}
	CMade(TIC &_Other, int)
		: m_Made((+[](TIC _Copy) { return _Copy; })(_Other)) // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_Made' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:12: warning: 'm_Made' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
	{
	}
	CMade(TIC (*_fMake)())
		: m_Made(_fMake()) // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_Made' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:12: warning: 'm_Made' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
	{
	}
	CMade()
		: m_Made() // C
	{
	}
};

// (3) A default member initializer that no constructor or braces of the
// translation unit use is a root where it is written (Assignment 25), as the
// old engine judges it.
struct CUnusedDefault : CPhaseActor
{
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pForeign = &g_Unused; // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_pForeign' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:52: warning: 'mp_pForeign' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf){{.*}}
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pFirst = mp_Pool.f_GetFirst(); // C
	DMibActorEntriesOf(mp_Pool) TIC mp_Free{&g_Unused}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:41: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
};
