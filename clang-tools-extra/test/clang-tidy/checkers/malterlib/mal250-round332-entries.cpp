// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 332, entries-of findings 1 and 2: a slot of an annotated collection
// is judged by the routine of an annotated pointer named directly; the
// closed list of uses holds for every tracked local, an inline-asm operand
// makes it prove nothing (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; };
inline CEntry g_Foreign;
namespace NR332
{
	template <typename T> struct TCPool { T *f_GetFirst() { return fg_ModelResult<T *>(*this); } };
	template <typename T> struct TCIndex
	{
		T &f_Slot(int _iIndex);
		T const &f_Slot(int _iIndex) const;
	};
}
void fg_Escape(CEntry *&_rp);
struct CState : CPhaseActor
{
	CState() : mp_rSlot(mp_Index.f_Slot(0)) {} // W (not reported by e07b8e655b6f) a use without a parent
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here{{.*}}
	void f_Slots()
	{
		(mp_Index.f_Slot(0) = nullptr) = &g_Foreign; // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one{{.*}}
		CEntry *&r = (mp_Index.f_Slot(0) = nullptr); // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given he{{.*}}
		r = &g_Foreign;
		fg_Escape(mp_Index.f_Slot(0) = nullptr); // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given he{{.*}}
		mp_Index.f_Slot(1) = mp_Pool.f_GetFirst(); // C
		CEntry *p = mp_Index.f_Slot(1); // C loaded at once
		(void)p;
	}
	void f_Asm()
	{
		CEntry *p = mp_Pool.f_GetFirst();
		asm("" : "=r"(p));
		mp_pCurrent = p; // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one{{.*}}
		CEntry *q = mp_Pool.f_GetFirst();
		mp_pCurrent = q; // C
	}
	DMibActorEntries(Destroy) NR332::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR332::TCIndex<CEntry *> mp_Index;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCurrent = nullptr;
	CEntry *&mp_rSlot;
	CEntry *&mp_rSlot2 = mp_Index.f_Slot(1); // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here{{.*}}
};
