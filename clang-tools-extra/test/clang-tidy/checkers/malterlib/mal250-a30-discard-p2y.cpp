// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-actor-phase.DebugExclusions: list}}" %s -- -std=c++23 -nostdinc++ -isystem %S/../Inputs/Headers/std -I %S/Inputs 2>/dev/null | not grep 'view-consumed discarded'

// Assignment 30 (the fourth audit of the views, F1; reviews/audit-views-4/var/p2y.cpp): a slot or collection bound to a
// call's non-const reference parameter (a function, a member, an overloaded operator, a lambda called in place,
// std::exchange) whose result is cast to void is no view consumed by the discard: it is reported where it is
// formed by both engines (and not listed as consumed under DebugExclusions: list).
// Part 2y: the "discarded" listing on a view given to an overloaded operator's reference parameter.
#include "mal250-a29-h3.h"
typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
TV fg_Id(TV _p);
struct CO { CO operator , (TV &_r) const { _r = fg_Id(nullptr); return *this; } CO operator , (TV *_p) const { *_p = fg_Id(nullptr); return *this; } };
struct CW { int operator , (TV &_r) const { _r = fg_Id(nullptr); return 0; } };
int fg_RefRet(TV &_r) { _r = fg_Id(nullptr); return 0; }
struct CM { int f(TV &_r) { _r = fg_Id(nullptr); return 0; } };
// CASE op-ref-void
void a01() { (void)(CO(), g_p); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:27: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:21: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE op-ref-stmt
void a02() { CO(), g_p; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:20: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE op-ptr-void
void a03() { (void)(CO(), &g_p); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:27: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:27: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE op-ref-int-result-void
void a04() { (void)(CW(), g_p); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:27: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:21: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE fn-ref-void
void a05() { (void)fg_RefRet(g_p); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:20: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE fn-ref-stmt
void a06() { fg_RefRet(g_p); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:24: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:14: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE member-ref-void
void a07() { (void)CM().f(g_p); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:27: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:20: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE op-ref-kept
void a08() { CO c = (CO(), g_p); (void)c; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:22: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE op-ref-comma-view
void a09() { (void)(CO(), (fg_Nop(), g_p)); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:27: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:21: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CASE op-ref-tested
void a10() { if ((CW(), g_p)) {} }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:25: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:19: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TPool mp_Pool;
	DMibActorEntriesOf(mp_Pool) TPC mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	struct CE { CE operator , (TPC &_r) const { _r.f_Insert(&g_Foreign); return *this; } CE operator , (CEntry *&_r) const { _r = &g_Foreign; return *this; } };
	// CASE e-op-coll-void
	void e01() { (void)(CE(), mp_Ptrs); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:22: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	// CASE e-op-slot-void
	void e02() { (void)(CE(), mp_pCur); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:22: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	// CASE e-op-coll-stmt
	void e03() { CE(), mp_Ptrs; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:21: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
};
