// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 29 (the third audit of DMibActorEntriesOf, F-A; CONTRACTS.md §2.5.0, 2026-12-03): a view of an annotated
// slot or collection formed through a cast that removes const from the OBJECT that contains it, whose declaration is
// const (`this` in a const member function, a `C const &` parameter). Both engines report every function: whether a
// view is const is decided where it is formed, by the old engine's condition, never by the declaration of the object
// the path starts at.
// F-A: a view of an annotated slot or collection formed through a cast that removes const from the OBJECT whose
// declaration is const (this in a const member function, a const reference or pointer parameter).
#include "mal250-a29-h3.h"
typedef char const *TV;
inline constexpr char gc_C = 'x';
struct CS { DMibStaticStorage TV m_p = &gc_C; };
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TPool mp_Pool;
	DMibActorEntriesOf(mp_Pool) TPC mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	void f1() const { CEntry **p = &const_cast<CApp *>(this)->mp_pCur; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:33: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:33: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
	void f2() const { fg_KeepRef(const_cast<CApp *>(this)->mp_Ptrs); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:31: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:20: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
	void f3(CApp const &_O) { CEntry **p = &const_cast<CApp &>(_O).mp_pCur; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:41: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:41: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
};
void f4(CS const &_s, char const *_pLocal) { TV *p = &const_cast<CS &>(_s).m_p; *p = _pLocal; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:54: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
