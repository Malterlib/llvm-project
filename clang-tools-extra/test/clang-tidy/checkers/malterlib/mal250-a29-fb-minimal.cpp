// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 29 (the third audit of DMibActorEntriesOf, F-B; CONTRACTS.md §2.5.0, 2026-12-03): a view made const where it
// is formed through a spelling the lowering normalizes (a comma) or by the const path of a const member function, then
// made writable again by a route that is no const-removing cast (void, an integer, a bit cast, an opaque callee, two
// levels, a cv-variant). Both engines report every function: the view is judged where it is formed; what happens to it
// afterwards can't lose the report.
// F-B: a view made const where it is formed (through a spelling the lowering normalizes, or by the const path of a
// const member function), made writable again by a way other than a cast that removes const from a pointer to the
// slot's type.
#include "mal250-a29-h3.h"
typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TPool mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	void f1() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *static_cast<CEntry **>(const_cast<void *>(static_cast<void const *>(pc))) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:45: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:57: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f2() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *reinterpret_cast<CEntry **>(reinterpret_cast<TUPtr>(pc)) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:45: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	void f3() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *__builtin_bit_cast(CEntry **, pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:45: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	void f4() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *fg_OpaqueUnconst(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:45: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	void f5() { CEntry *const *pc = (fg_Nop(), &mp_pCur); CEntry *const *const *ppc = &pc; **const_cast<CEntry ***>(ppc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:45: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	void f6() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *const_cast<CEntry const **>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:45: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:57: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void f7() const { *__builtin_bit_cast(CEntry **, &mp_pCur) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:51: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:51: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	void f8() const { *fg_OpaqueUnconst(&mp_pCur) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:38: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:38: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
};
void f9(char const *_pLocal) { TV const *pc = (fg_Nop(), &g_p); *reinterpret_cast<TV *>(reinterpret_cast<TUPtr>(pc)) = _pLocal; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:58: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
