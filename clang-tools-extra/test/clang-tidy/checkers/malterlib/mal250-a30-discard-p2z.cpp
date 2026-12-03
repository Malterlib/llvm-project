// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-actor-phase.DebugExclusions: list}}" %s -- -std=c++23 -nostdinc++ -isystem %S/../Inputs/Headers/std -I %S/Inputs 2>/dev/null | not grep 'view-consumed discarded'

// Assignment 30 (the fourth audit of the views, F1; reviews/audit-views-4/var/p2z.cpp): a slot or collection bound to a
// call's non-const reference parameter (a function, a member, an overloaded operator, a lambda called in place,
// std::exchange) whose result is cast to void is no view consumed by the discard: it is reported where it is
// formed by both engines (and not listed as consumed under DebugExclusions: list).
// Part 2z: can the "discarded" listing of a call's reference argument stand without a report?
#include "mal250-a29-h3.h"
typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
TV fg_Id(TV _p);
int fg_RefRet(TV &_r);
int fg_FwdRet(auto &&_r);
template <class T> int fg_TRef(T &_r);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TPool mp_Pool;
	DMibActorEntriesOf(mp_Pool) TIC mp_Free;
	DMibActorEntriesOf(mp_Pool) TPC mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	int fp_Take(DMibActorEntriesOf(mp_Pool) CEntry *&_rp);
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:51: warning: '_rp' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its type neither points to {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:51: warning: '_rp' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its type neither points to {{.*}}
	int fp_TakeC(DMibActorEntriesOf(mp_Pool) TPC &_r);
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:48: warning: '_r' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its type neither points to a{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:48: warning: '_r' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its type neither points to a{{.*}}
	// CASE e-popinto-void
	void e01() { (void)(mp_Free.f_PopInto(mp_pCur), 0); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:40: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:22: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	// CASE e-annotated-ref-param-void
	void e02() { (void)fp_Take(mp_pCur); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:29: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:21: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	// CASE e-annotated-coll-param-void
	void e03() { (void)fp_TakeC(mp_Ptrs); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:30: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:21: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	// CASE e-coll-nonconst-member-void
	void e04() { (void)mp_Ptrs.f_Pop(); }
	// CASE e-coll-slot-accessor-void
	void e05() { (void)mp_Ptrs.f_Slot(0); }
	// CASE e-tmpl-ref-void
	void e06() { (void)fg_TRef(mp_Ptrs); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:29: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:21: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	// CASE e-swapin-void
	void e07() { (void)(mp_Free.f_SwapIn(mp_pCur), 0); }
};
// CASE s-fwd-void
void s01() { (void)fg_FwdRet(g_p); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:20: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE s-tmpl-ref-void
void s02() { (void)fg_TRef(g_p); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:20: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE s-exchange-void
void s03() { (void)std::exchange(g_p, fg_Id(nullptr)); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:20: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE s-lambda-in-place-ref-void
void s04() { (void)[](TV &_r) { _r = fg_Id(nullptr); return 0; }(g_p); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:38: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:20: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE s-static-cast-void
void s05() { static_cast<void>(fg_RefRet(g_p)); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:42: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:32: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE s-cond-void
void s06() { (void)(fg_B() ? fg_RefRet(g_p) : 0); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:40: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
