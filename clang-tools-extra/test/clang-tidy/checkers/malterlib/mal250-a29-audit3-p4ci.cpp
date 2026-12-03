// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 29: the third audit's hand cases p4ci.cpp (reviews/audit-entries-3/var/), run by both engines; `//@ W` marks
// wrong code, `//@ C` correct code. F-A and F-B cases are reported by both engines.
// The integer / bit-cast routes from a const view formed without a normalized spelling, in a const and a non-const member function.
#include "mal250-a29-h3.h"
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TPool mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	//@ W b1-const-fn-integer-direct
	void b1() const { TUPtr u = reinterpret_cast<TUPtr>(&mp_pCur); *reinterpret_cast<CEntry **>(u) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:30: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:54: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W b2-nonconst-fn-const-view-integer
	void b2() { CEntry *const *pc = &mp_pCur; TUPtr u = reinterpret_cast<TUPtr>(pc); *reinterpret_cast<CEntry **>(u) = &g_Foreign; }
	//@ W b3-const-fn-bit-cast
	void b3() const { *__builtin_bit_cast(CEntry **, &mp_pCur) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:51: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:51: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W b4-nonconst-fn-const-view-bit-cast
	void b4() { CEntry *const *pc = &mp_pCur; *__builtin_bit_cast(CEntry **, pc) = &g_Foreign; }
	//@ W b5-const-fn-memcpy
	void b5() const { CEntry *const *pc = &mp_pCur; CEntry **p; memcpy(&p, &pc, sizeof p); *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:40: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:40: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W b6-const-fn-opaque-callee
	void b6() const { *fg_OpaqueUnconst(&mp_pCur) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:38: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:38: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W b7-const-fn-void
	void b7() const { *static_cast<CEntry **>(const_cast<void *>(static_cast<void const *>(&mp_pCur))) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:21: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:89: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:103: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:89: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W b8-const-fn-const-cast-slot
	void b8() const { *const_cast<CEntry **>(&mp_pCur) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:55: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:43: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ W b9-const-fn-const-cast-slot-kept
	void b9() const { CEntry **p = const_cast<CEntry **>(&mp_pCur); *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:33: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	//@ C end
	void c() {}
};
