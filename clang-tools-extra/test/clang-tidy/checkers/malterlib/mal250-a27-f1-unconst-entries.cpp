// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=BOTH %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Assignment 27, F1 (the second audit of DMibActorEntriesOf; CONTRACTS.md §2.5.0 "A cast that removes const forms a
// view"): a cast that removes const from a pointer or reference to a slot or collection type is a FORMATION of a
// non-const view where it is written: of the declaration its operand names, judged where the view is used; of what it
// can't be told to name (a value held in a local, a call's result), Unfollowed at the cast for each rule that has an
// annotated declaration of the pointee type (named by the first of them).
// Phase 2 of malterlib-cast-away-const (CONTRACTS.md §2.12): the declarations the view is of are those that check's
// peeling traces the operand back to (a pointer local written only by its initializer, a reference local, conditionals,
// commas, casts that keep the object), judged where the view is used, and when it is stored through, at the cast; what
// traces to no declaration (a call's result) keeps the type-keyed Unfollowed while malterlib-cast-away-const is off and
// is that check's report when it is on (the BOTH run).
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
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:39: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:62: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_Conditional() { CEntry *const *pc = fg_B() ? &mp_pCur : &mp_pOther; *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:45: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:78: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_ConditionalNull() { CEntry *const *pc = fg_B() ? &mp_pCur : nullptr; *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:79: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:49: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:79: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_Addressof() { CEntry *const *pc = __builtin_addressof(mp_pCur); *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:43: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:74: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_StaticCast() { CEntry *const *pc = static_cast<CEntry **>(&mp_pCur); *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:79: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:44: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:79: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_CStyle() { CEntry *const *pc = (CEntry **)&mp_pCur; *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:40: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:62: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_Statement() { CEntry *const *pc = ({ &mp_pCur; }); *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:43: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:61: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_Collection() { TCFree<CEntry> const *pc = fg_B() ? &mp_Free : &mp_OtherFree; const_cast<TCFree<CEntry> *>(pc)->f_InsertLast(&g_Foreign); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:51: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:86: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
	void f_PointerForm() { TCPointers<CEntry> const *pc = (fg_Nop(), &mp_Ptrs); const_cast<TCPointers<CEntry> *>(pc)->f_Insert(&g_Foreign); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:56: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:78: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
	void f_PointerSlot() { CEntry *const *pc = (fg_Nop(), &mp_Ptrs.f_Slot(0)); *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:57: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:78: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_IntrusiveSlot() { CEntry *const *pc = (fg_Nop(), &mp_Free.f_FirstSlot()); *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:84: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:59: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:84: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_Parameter(DMibActorEntriesOf(mp_Pool) CEntry *_pA) { CEntry *const *pc = (fg_Nop(), &_pA); *const_cast<CEntry **>(pc) = &g_Foreign; mp_pCur = _pA; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_pA' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:101: warning: '_pA' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:82: warning: '_pA' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:101: warning: '_pA' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is{{.*}}
	// The direct form, which neither engine reported before (a gain).
	void f_Direct() { CEntry *const *pc = &mp_pCur; *const_cast<CEntry **>(pc) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:51: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_DirectCStyle() { CEntry *const *pc = &mp_pCur; CEntry **p = (CEntry **)pc; *p = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:69: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_DirectCollection() { TCFree<CEntry> const *pc = &mp_Free; const_cast<TCFree<CEntry> *>(pc)->f_InsertLast(&g_Foreign); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:67: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
	void f_Copied() { CEntry *const *pc = &mp_pCur; CEntry *const *pc2 = pc; *const_cast<CEntry **>(pc2) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:76: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_CallResult() { *const_cast<CEntry **>(fg_ConstSlot()) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:25: warning: const is taken away here from what 'fg_ConstSlot' returns, which isn't declared {{.*}}
	// In one expression: of the declaration the operand names, judged where the view is used.
	void f_OneExpressionKept() { CEntry **p = const_cast<CEntry **>(static_cast<CEntry *const *>(&mp_pCur)); *p = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:44: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_OneExpressionGiven() { fg_Take(const_cast<CEntry **>(static_cast<CEntry *const *>((fg_Nop(), &mp_pCur)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:40: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_OneExpressionStored() { *const_cast<CEntry **>(static_cast<CEntry *const *>(&mp_pCur)) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:98: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f_OneExpressionRead() { mp_pOther = *const_cast<CEntry **>(static_cast<CEntry *const *>(&mp_pCur)); } // C
	void f_OneExpressionUnannotated() { *const_cast<CEntry **>(static_cast<CEntry *const *>(&mp_pOther)) = &g_Foreign; } // C
	// A const view never cast back stays one.
	void f_ConstOnly() { CEntry *const *pc = &mp_pCur; mp_pOther = *pc; } // C
	// A local pointer to const of an unannotated slot made writable: what it points to can't be told, reported.
	void f_Unannotated() { CEntry *const *pc = &mp_pOther; *const_cast<CEntry **>(pc) = &g_Foreign; } // C (right code: the cast is traced to mp_pOther, which carries no annotation; CONTRACTS.md §2.12 phase 2)
	// A cast to a type no annotated declaration has is nothing.
	void f_OtherType(int const *_p) { *const_cast<int *>(_p) = 1; } // C
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:37: warning: const is taken away here from what '_p' points to, which its callers may give as{{.*}}
	void f_ConstThis() const { const_cast<CApp *>(this)->mp_pOther = nullptr; } // C
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:29: warning: const is taken away here from the object 'f_ConstThis' is called on, which its c{{.*}}
};
