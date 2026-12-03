// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 27, F1 (the second audit of DMibActorEntriesOf; CONTRACTS.md §2.5.0 "A cast that removes const forms a
// view"): a cast that removes const from a pointer or reference to a slot or collection type is a FORMATION of a
// non-const view where it is written: of the declaration its operand names, judged where the view is used; of what it
// can't be told to name (a value held in a local, a call's result), Unfollowed at the cast for each rule that has an
// annotated declaration of the pointee type (named by the first of them).
#include "malterlib-actor-phase.h"

struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
template <typename T> struct TCPool { T *f_GetFirst(); };
template <typename T> struct DMibIntrusiveCollection TCFree
{
	using value_type = T;
	void f_InsertLast(T *_p);
	T *&f_FirstSlot();
	T *const &f_FirstSlot() const;
};
template <typename T> struct TCPointers
{
	using value_type = T *;
	T *&f_Slot(int);
	T *const &f_Slot(int) const;
	void f_Insert(T *_p);
};
bool fg_B();
void fg_Nop();
void fg_Take(CEntry **_p);
CEntry *const *fg_ConstSlot();

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) TCPointers<CEntry> mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	CEntry *mp_pOther = nullptr;
	TCFree<CEntry> mp_OtherFree;

	// Made const through a spelling the lowering normalizes, kept in a local pointer to const, made writable by a cast:
	// the cast is a view formed of what can't be told (the old engine reports the formation instead).
	void f_Comma() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_Conditional() { CEntry *const *pc = fg_B() ? &mp_pCur : &mp_pOther; *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_ConditionalNull() { CEntry *const *pc = fg_B() ? &mp_pCur : nullptr; *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:79: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_Addressof() { CEntry *const *pc = __builtin_addressof(mp_pCur); *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_StaticCast() { CEntry *const *pc = static_cast<CEntry **>(&mp_pCur); *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:79: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_CStyle() { CEntry *const *pc = (CEntry **)&mp_pCur; *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_Statement() { CEntry *const *pc = ({ &mp_pCur; }); *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_Collection() { TCFree<CEntry> const *pc = fg_B() ? &mp_Free : &mp_OtherFree; const_cast<TCFree<CEntry> *>(pc)->f_InsertLast(&g_Foreign); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void f_PointerForm() { TCPointers<CEntry> const *pc = (fg_Nop(), &mp_Ptrs); const_cast<TCPointers<CEntry> *>(pc)->f_Insert(&g_Foreign); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void f_PointerSlot() { CEntry *const *pc = (fg_Nop(), &mp_Ptrs.f_Slot(0)); *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_IntrusiveSlot() { CEntry *const *pc = (fg_Nop(), &mp_Free.f_FirstSlot()); *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:84: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_Parameter(DMibActorEntriesOf(mp_Pool) CEntry *_pA) { CEntry *const *pc = (fg_Nop(), &_pA); *const_cast<CEntry **>(pc) = &g_Foreign; mp_pCur = _pA; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_pA' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:101: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	// The direct form, which neither engine reported before (a gain).
	void f_Direct() { CEntry *const *pc = &mp_pCur; *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_DirectCStyle() { CEntry *const *pc = &mp_pCur; CEntry **p = (CEntry **)pc; *p = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_DirectCollection() { TCFree<CEntry> const *pc = &mp_Free; const_cast<TCFree<CEntry> *>(pc)->f_InsertLast(&g_Foreign); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void f_Copied() { CEntry *const *pc = &mp_pCur; CEntry *const *pc2 = pc; *const_cast<CEntry **>(pc2) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_CallResult() { *const_cast<CEntry **>(fg_ConstSlot()) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	// In one expression: of the declaration the operand names, judged where the view is used.
	void f_OneExpressionKept() { CEntry **p = const_cast<CEntry **>(static_cast<CEntry *const *>(&mp_pCur)); *p = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_OneExpressionGiven() { fg_Take(const_cast<CEntry **>(static_cast<CEntry *const *>((fg_Nop(), &mp_pCur)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void f_OneExpressionStored() { *const_cast<CEntry **>(static_cast<CEntry *const *>(&mp_pCur)) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
	void f_OneExpressionRead() { mp_pOther = *const_cast<CEntry **>(static_cast<CEntry *const *>(&mp_pCur)); } // C
	void f_OneExpressionUnannotated() { *const_cast<CEntry **>(static_cast<CEntry *const *>(&mp_pOther)) = &g_Foreign; } // C
	// A const view never cast back stays one.
	void f_ConstOnly() { CEntry *const *pc = &mp_pCur; mp_pOther = *pc; } // C
	// A local pointer to const of an unannotated slot made writable: what it points to can't be told, reported.
	void f_Unannotated() { CEntry *const *pc = &mp_pOther; *const_cast<CEntry **>(pc) = &g_Foreign; } // W (right code, reported by the decision: what a local pointer to const points to can't be told)
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	// A cast to a type no annotated declaration has is nothing.
	void f_OtherType(int const *_p) { *const_cast<int *>(_p) = 1; } // C
	void f_ConstThis() const { const_cast<CApp *>(this)->mp_pOther = nullptr; } // C
};
