// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// DMibReturnsPartOrStatic() (R407 (b)) for who calls it: how long the result lives, and nothing else. The result is no part of the object for the
// phases of a collection, nor for malterlib-cast-away-const; kept beyond the object it is reported as any view of it (KeptConstParameters).
// W: reported; C: clean.
#include "malterlib-actor-phase.h"
#define PART DMibReturnsPart()
#define WORD DMibReturnsPartOrStatic()
using namespace NMib::NConcurrency; using CMap = NMib::NContainer::TCMap<int, int>; template <typename T> using TCVec = NMib::NContainer::TCVector<T>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; int m_n; }; extern CState g_State; struct CS { int m_n; }; inline CS const gc_Empty{};
struct CSlot { CState m_State; bool m_b; PART CState &f_Part() { return m_State; }
	WORD CState &f_Either() { return m_b ? m_State : g_State; } // C
	WORD CState &f_Declared(); CState &f_NoWord(); PART CState &f_Wrong() { return g_State; } }; // W the word that credits
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'f_Wrong' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (th{{.*}}
CState &fg_Either(WORD CState &_s) { return _s.m_n ? _s : g_State; } // C
struct CApp : CPhaseActor { CSlot mp_Slot; CState mp_State; DMibActorEntries(Destroy) CMap mp_Map;
	DMibActorPhase(Destroy) void a1() { mp_Slot.f_Part().m_Items.f_Clear(); } // C a part of this actor
	DMibActorPhase(Destroy) void a2() { mp_Slot.f_Either().m_Items.f_Clear(); } // W it can be another object's
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a3() { mp_Slot.f_Declared().m_Items.f_Clear(); } // W the same where it is only declared
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a4() { mp_Slot.f_NoWord().m_Items.f_Clear(); } // W as without a word
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a5() { fg_Either(mp_State).m_Items.f_Clear(); } // W by a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a6() { auto &r = mp_Slot.f_Either(); r.m_Items.f_Clear(); } // W by a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a7() { g_State.m_Items.f_Clear(); } // W written directly
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void a8() { mp_Slot.f_Either().m_Items.f_Clear(); } // W outside of the phase
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void a9() { CSlot l; l.f_Either().m_Items.f_Clear(); } // W of a local, which it needn't be
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};
struct CHold { CS m_s; bool m_b; WORD CS const &f_Get() const { return m_b ? m_s : gc_Empty; } }; CS const &fg_Get(WORD CS const &_s) { return _s.m_n ? _s : gc_Empty; } inline CS const *g_p; int fg_Use(CS const &_s); struct CView { CS const &m_r; }; WORD CView fg_View(WORD CS const &_s); // W on no object
// CHECK-MESSAGES: :[[@LINE-1]]:262: warning: 'fg_View' is declared to return a part of the object it is called on, or an object with static storage (DMibReturnsPartOrStatic), but it is called on {{.*}}
