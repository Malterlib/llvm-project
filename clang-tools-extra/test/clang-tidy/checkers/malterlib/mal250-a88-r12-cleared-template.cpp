// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 88 (the twelfth review's d02h-cleared-plain.cpp, its marks: W must warn, C must stay clean; the decided verdicts of the
// coordinator's decisions on the review): every report pinned.
// run12.sh: d02e without the template: the same pointer declared DMibActorEntryCleared
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; };
struct CApp : NMib::NConcurrency::CPhaseActor
{
	TCMap<int, CEntry> mp_Items;
	DMibActorEntryCleared(mp_Items) CEntry *mp_pCur = nullptr; // C
	void f_A(int _Key) { mp_Items.f_Remove(_Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Items' loses an entry here, but 'mp_pCur', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
template <typename T>
struct TCApp2 : NMib::NConcurrency::CPhaseActor
{
	TCMap<int, T> mp_Items;
	DMibActorEntryCleared(mp_Items) T *mp_pCur = nullptr; // C
	void f_A(int _Key) { mp_Items.f_Remove(_Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Items' loses an entry here, but 'mp_pCur', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_B(int _Key) { mp_pCur = mp_Items.f_FindEqual(_Key); } // C: an entry looked up
};
template struct TCApp2<CEntry>;
template <typename T>
struct TCApp3 : NMib::NConcurrency::CPhaseActor
{
	TCMap<int, CEntry> mp_Items;
	DMibActorEntryCleared(mp_Items) T *mp_pCur = nullptr; // C
	void f_A(int _Key) { mp_Items.f_Remove(_Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Items' loses an entry here, but 'mp_pCur', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
template struct TCApp3<CEntry>;
