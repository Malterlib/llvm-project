// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The thirteenth review's F2 (Assignment 89 group 1x): after a removal, a test of the pointer declared
// DMibActorEntryCleared for null, followed by its clearing where it isn't null, clears it on every way (where the test
// finds it null it is null already). Anything that disturbs between the removal and the test, or a test of another
// pointer, doesn't.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CE { int m_V = 0; };
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<int, CE> mp_Cleared;
	DMibActorEntryCleared(mp_Cleared) CE *mp_pCur = nullptr;
	CE *mp_pOther = nullptr;
	void f_Helper();
	DMibActorPhase(Destroy) void fp_C1() { mp_Cleared.f_Remove(1); if (mp_pCur) mp_pCur = nullptr; } // C
	DMibActorPhase(Destroy) void fp_C2() { mp_Cleared.f_Remove(1); if (mp_pCur != nullptr) mp_pCur = nullptr; } // C
	DMibActorPhase(Destroy) void fp_C3() { mp_Cleared.f_Remove(1); if (!mp_pCur) return; mp_pCur = nullptr; } // C
	DMibActorPhase(Destroy) void fp_C4() { mp_Cleared.f_Remove(1); if (mp_pCur == nullptr) return; mp_pCur = nullptr; } // C
	DMibActorPhase(Destroy) void fp_W1() { mp_Cleared.f_Remove(1); if (mp_pCur) f_Helper(); } // W not cleared where it isn't null
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Cleared' loses an entry here, but 'mp_pCur', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	DMibActorPhase(Destroy) void fp_W2() { mp_Cleared.f_Remove(1); if (mp_pOther) mp_pCur = nullptr; } // W a test of another pointer
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Cleared' loses an entry here, but 'mp_pCur', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	DMibActorPhase(Destroy) void fp_W3() { mp_Cleared.f_Remove(1); f_Helper(); if (mp_pCur) mp_pCur = nullptr; } // W a call between
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Cleared' loses an entry here, but 'mp_pCur', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	DMibActorPhase(Destroy) void fp_W4() { mp_Cleared.f_Remove(1); if (mp_pCur) { f_Helper(); mp_pCur = nullptr; } } // W a call before the clearing
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Cleared' loses an entry here, but 'mp_pCur', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
