// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-actor-phase.DebugExclusions: list}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null > %t.implicit1.txt && FileCheck --input-file=%t.implicit1.txt %s --check-prefix=CONSUMED --implicit-check-not=view-consumed && grep -E 'view-consumed' %t.implicit1.txt | count 8

// Assignment 29 (CONTRACTS.md §2.5.0, 2026-12-03, 'What "consumed on the spot" is'): a view formed without the old
// engine's const condition is consumed on the spot only by a closed list of four (loaded through, tested, discarded,
// a store's destination); under DebugExclusions: list the new engine prints each as `view-consumed <how> <where>
// '<declaration>'` (the first RUN line: no other line is printed). The old engine reports every formation here; the
// new one reports those one step away from the four, which are not consumptions.
#include "malterlib-actor-phase.h"

typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
inline TV const *g_ppAny = nullptr;
template <class T> T g_Kept{};
void fg_Nop();
void fg_Keep(TV *_p);
TV fg_Id(TV _p);

// The four consumptions of a view formed without the old engine's const condition.
void fg_Loaded() { TV l = *(fg_Nop(), &g_p); (void)l; }
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:39: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
void fg_Tested() { (void)((fg_Nop(), &g_p) == g_ppAny); }
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:38: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
void fg_Discarded() { (void)(fg_Nop(), &g_p); }
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:40: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
void fg_Stored() { *(fg_Nop(), &g_p) = &gc_C; }
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:32: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
void fg_StoredBoth() { *(fg_Nop(), &g_p) = *(fg_Nop(), &g_p); }
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}

// One step away from each: none of these is a consumption.
void fg_AddressOfLoad() { TV *p = &*&g_p; *p = fg_Id(nullptr); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:37: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
void fg_TestedThenKept() { TV *q = (&g_p == g_ppAny) ? &g_p : nullptr; *q = fg_Id(nullptr); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
void fg_DiscardedCommaLeftKeeps() { TV *q = nullptr; (void)(q = &g_p, 0); *q = fg_Id(nullptr); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:65: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:65: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
void fg_DiscardedCallGiven() { (void)fg_Keep((fg_Nop(), &g_p)); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:46: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
void fg_StoredRightSideView() { *(fg_Nop(), &g_Kept<TV *>) = &g_p; *g_Kept<TV *> = fg_Id(nullptr); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:62: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:62: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
void fg_StoredResultKept() { TV *q = &(*(fg_Nop(), &g_p) = nullptr); *q = fg_Id(nullptr); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:38: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:52: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}

// CONSUMED-DAG: view-consumed a store's destination {{.*}}mal250-a29-consumptions.cpp:14:28 'g_p'
// CONSUMED-DAG: view-consumed loaded {{.*}}mal250-a29-consumptions.cpp:22:27 'g_p'
// CONSUMED-DAG: view-consumed tested {{.*}}mal250-a29-consumptions.cpp:24:27 'g_p'
// CONSUMED-DAG: view-consumed discarded {{.*}}mal250-a29-consumptions.cpp:26:41 'g_p'
// CONSUMED-DAG: view-consumed a store's destination {{.*}}mal250-a29-consumptions.cpp:28:20 'g_p'
// CONSUMED-DAG: view-consumed loaded {{.*}}mal250-a29-consumptions.cpp:30:44 'g_p'
// CONSUMED-DAG: view-consumed a store's destination {{.*}}mal250-a29-consumptions.cpp:30:24 'g_p'
// CONSUMED-DAG: view-consumed a store's destination {{.*}}mal250-a29-consumptions.cpp:50:40 'g_p'
