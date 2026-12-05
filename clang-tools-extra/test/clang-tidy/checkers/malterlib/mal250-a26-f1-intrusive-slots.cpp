// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 26, F1 (the first audit of DMibActorEntriesOf): a reference to a
// slot given by a call on an INTRUSIVE-form collection (`T *&`, from an
// accessor with a const twin or `operator []`) is judged as the pointer
// form's slot result: loaded at once, or the left side of an assignment whose
// right side is proven; anything else is reported at the call.
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);

struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
template <typename T> struct TCPool { T *f_GetFirst() { return fg_ModelResult<T *>(*this); } };
namespace NQ
{
	template <typename T> struct DMibIntrusiveCollection TCList
	{
		using value_type = T;
		T *&f_FirstSlot();
		T *const &f_FirstSlot() const;
		T *&f_NoTwin();
		T *&operator [] (int);
		T *const &operator [] (int) const;
	};
	template <typename T> struct DMibIntrusiveCollection TCList2
	{
		T *&f_FirstSlot();
		T *const &f_FirstSlot() const;
	};
}

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NQ::TCList<CEntry> mp_List;
	DMibActorEntriesOf(mp_Pool) NQ::TCList2<CEntry> mp_List2;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	void f(CEntry *_p, bool _b)
	{
		mp_List.f_FirstSlot() = _p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_List' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_List.f_FirstSlot() = &g_Foreign; // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_List' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_List[0] = _p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_List' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_List2.f_FirstSlot() = _p; // W (no value_type)
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_List2' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be o{{.*}}
		(mp_List.f_FirstSlot()) = _p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_List' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_List.f_FirstSlot() = _b ? _p : nullptr; // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_List' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_List.f_FirstSlot() = mp_pCur; // C
		mp_List.f_FirstSlot() = mp_Pool.f_GetFirst(); // C
		mp_List.f_FirstSlot() = nullptr; // C
		mp_pCur = mp_List.f_FirstSlot(); // C (a slot loaded at once; the old engine reports it)
		mp_List.f_FirstSlot() = mp_List.f_FirstSlot(); // C (the same; the old engine reports it)
	}
};
