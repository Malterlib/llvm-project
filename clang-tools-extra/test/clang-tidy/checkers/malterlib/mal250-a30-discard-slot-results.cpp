// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-actor-phase.DebugExclusions: list}}" %s -- -std=c++23 -nostdinc++ -isystem %S/../Inputs/Headers/std -I %S/Inputs 2>/dev/null > %t.implicit1.txt && FileCheck --input-file=%t.implicit1.txt %s --check-prefix=LISTED --implicit-check-not=view-consumed && grep -E 'view-consumed' %t.implicit1.txt | count 2

// Assignment 30: the slot a collection call gives by reference is listed as consumed by a discard only where that
// view itself is what the cast to void discards (its address, through a comma); given to a call whose result is
// discarded, or kept in a static's initializer, it is reported. The last RUN line pins the two listings.
#include "mal250-a29-h3.h"
int fg_RefTake(CEntry *&_r);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TPool mp_Pool;
	DMibActorEntriesOf(mp_Pool) TPC mp_Ptrs;
	void f1() { (void)&mp_Ptrs.f_Slot(0); } // the slot's view itself discarded: consumed
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:20: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	void f2() { (void)fg_RefTake(mp_Ptrs.f_Slot(0)); } // given to a call whose result is discarded: reported
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:31: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:20: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	void f3() { (void)(fg_Nop(), &mp_Ptrs.f_Slot(0)); } // discarded through a comma: consumed
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:31: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	void f4() { static int s = [&]() { static CEntry **const vt0 = &mp_Ptrs.f_Slot(0); (void)vt0; return 0; }(); (void)s; } // a static's initializer: reported
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:65: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
};

// LISTED-DAG: view-consumed discarded {{.*}}mal250-a30-discard-slot-results.cpp:14:21 'mp_Ptrs'
// LISTED-DAG: view-consumed discarded {{.*}}mal250-a30-discard-slot-results.cpp:19:32 'mp_Ptrs'
