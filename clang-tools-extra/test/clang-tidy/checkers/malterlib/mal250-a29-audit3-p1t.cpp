// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 29: the third audit's hand cases p1t.cpp (reviews/audit-entries-3/var/), run by both engines; `//@ W` marks
// wrong code, `//@ C` correct code. F-A and F-B cases are reported by both engines.
// Audit entries-3, part 1 (iii): views formed through `const_cast<C *>(this)` (the `this` refinement).
#include "mal250-a29-h3.h"
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TPool mp_Pool;
	DMibActorEntriesOf(mp_Pool) TIC mp_Free;
	DMibActorEntriesOf(mp_Pool) TPC mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	DMibActorEntriesOf(mp_Pool) mutable CEntry *mp_pMut = nullptr;
	CEntry *mp_pOther = nullptr;

	//@ W t01-const-fn-slot-pointer-local
	void t01() const { CEntry **p = &const_cast<CApp *>(this)->mp_pCur; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t02-nonconst-fn-slot-pointer-local
	void t02() { CEntry **p = &const_cast<CApp *>(this)->mp_pCur; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t03-plain-slot-pointer-local
	void t03() { CEntry **p = &mp_pCur; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t04-const-fn-slot-reference-local
	void t04() const { CEntry *&r = const_cast<CApp *>(this)->mp_pCur; r = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t05-const-fn-slot-given
	void t05() const { fg_TakeSlot(&const_cast<CApp *>(this)->mp_pCur); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:33: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:33: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t06-const-fn-collection-reference-local
	void t06() const { TPC &r = const_cast<CApp *>(this)->mp_Ptrs; r.f_Insert(&g_Foreign); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:30: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:30: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	//@ W t07-const-fn-collection-given
	void t07() const { fg_KeepRef(const_cast<CApp *>(this)->mp_Ptrs); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:32: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:21: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	//@ W t08-const-fn-ref-this-slot-local
	void t08() const { CEntry **p = &const_cast<CApp &>(*this).mp_pCur; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t09-const-fn-this-local-then-slot
	void t09() const { CApp *pThis = const_cast<CApp *>(this); CEntry **p = &pThis->mp_pCur; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:74: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:74: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t10-mutable-slot-pointer-local
	void t10() const { CEntry **p = &mp_pMut; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pMut' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:34: warning: 'mp_pMut' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t11-cstyle-this-slot-local
	void t11() const { CEntry **p = &((CApp *)this)->mp_pCur; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t12-const-fn-intrusive-slot-local
	void t12() const { CEntry *&r = const_cast<CApp *>(this)->mp_Free.f_FirstSlot(); r = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:34: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	//@ W t13-const-fn-slot-stored-member
	void t13() const { const_cast<CApp *>(this)->mp_pp = &const_cast<CApp *>(this)->mp_pCur; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:55: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	CEntry **mp_pp = nullptr;
	//@ W t14-const-fn-lambda-ref-capture
	void t14() const { CEntry *&r = const_cast<CApp *>(this)->mp_pCur; auto f = [&r] { r = &g_Foreign; }; fg_KeepRef(f); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t15-const-fn-slot-pointer-returned
	CEntry **t15() const { return &const_cast<CApp *>(this)->mp_pCur; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:32: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:32: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t16-explicit-object-slot-local
	void t16(this CApp const &_Self) { CEntry **p = &const_cast<CApp &>(_Self).mp_pCur; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:50: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:50: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t17-other-object-unconst-slot-local
	void t17(CApp const &_O) { CEntry **p = &const_cast<CApp &>(_O).mp_pCur; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:42: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:42: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W t18-other-object-pointer-unconst-slot-local
	void t18(CApp const *_pO) { CEntry **p = &const_cast<CApp *>(_pO)->mp_pCur; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:43: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:43: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ C c01-const-fn-slot-store-null
	void c01() const { const_cast<CApp *>(this)->mp_pCur = nullptr; }
};
