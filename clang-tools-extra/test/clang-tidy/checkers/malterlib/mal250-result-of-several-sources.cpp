// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// A function that declares more than one source of its result can return either: who calls it credits what every source grants, and no more
// (R410 (a)). W: reported; C: clean.
#include "malterlib-actor-phase.h"
#define PART DMibReturnsPart()
#define REACH DMibReturnsReachable()
#define FWD DMibForwardsArgument
using namespace NMib::NConcurrency; using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; int m_n; }; extern CState g_State;
struct CSlot { CState m_State; bool m_b;
	PART CState &f_PartReach(REACH CState &_r) { return _r.m_n ? m_State : _r; } // C each return is one of them
	REACH CState &f_ReachPart(PART CState &_r); PART CState &f_PartPart(PART CState &_r); PART CState &f_Key(CState &_r); PART CState &f_PartFwd(FWD CState &_r); };
CState &fg_PartReach(PART CState &_a, REACH CState &_b); CState &fg_PartPart(PART CState &_a, PART CState &_b); CState &fg_PartKey(PART CState &_a, CState const &_b); CState &fg_PartFwd(PART CState &_a, FWD CState &_b);
CMap &fg_PartPartM(PART CMap &_a, PART CMap &_b); CMap &fg_PartReachM(PART CMap &_a, REACH CMap &_b);
struct CApp : CPhaseActor { CSlot mp_Slot; CState mp_State; CState mp_State2; CState *mp_pOther;
	DMibActorPhase(Destroy) void a01() { mp_Slot.f_PartReach(mp_State).m_Items.f_Clear(); } // W what is reachable can be another object's
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a02() { mp_Slot.f_ReachPart(mp_State).m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a03() { fg_PartReach(mp_State, mp_State2).m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a04() { mp_Slot.f_PartPart(mp_State).m_Items.f_Clear(); } // C both are this object's
	DMibActorPhase(Destroy) void a05() { fg_PartPart(mp_State, mp_State2).m_Items.f_Clear(); } // C
	DMibActorPhase(Destroy) void a06() { mp_Slot.f_PartPart(*mp_pOther).m_Items.f_Clear(); } // W one is another object's
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a07(CState &_s) { mp_Slot.f_PartPart(_s).m_Items.f_Clear(); } // C a parameter of a function of the phase is judged at its callers (D6), and so is what each source grants
	DMibActorPhase(Destroy) void a08(CSlot &_s) { _s.f_PartPart(mp_State).m_Items.f_Clear(); } // C
	DMibActorPhase(Destroy) void a09(CState &_s) { fg_PartPart(_s, mp_State).m_Items.f_Clear(); } // C
	DMibActorPhase(Destroy) void a10(CState &_s) { fg_PartPart(mp_State, _s).m_Items.f_Clear(); } // C
	DMibActorPhase(Destroy) void a11() { mp_Slot.f_Key(*mp_pOther).m_Items.f_Clear(); } // C one that is only looked at is no source
	DMibActorPhase(Destroy) void a12() { fg_PartKey(mp_State, *mp_pOther).m_Items.f_Clear(); } // C
	DMibActorPhase(Destroy) void a13() { auto &r = mp_Slot.f_PartReach(mp_State); r.m_Items.f_Clear(); } // W by a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a14() { auto &r = mp_Slot.f_PartPart(mp_State); r.m_Items.f_Clear(); } // C
	DMibActorPhase(Destroy) void a15() { auto *p = &fg_PartPart(mp_State, g_State); p->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a16() { mp_Slot.f_PartFwd(*mp_pOther).m_Items.f_Clear(); } // W it can be what is forwarded
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a17() { fg_PartFwd(mp_State, *mp_pOther).m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a19(CState &_s) { fg_PartPart(_s, g_State).m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void a20(CState &_s) { fg_PartPart(_s, mp_State).m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void a21() { CState l; fg_PartPart(l, mp_State).m_Items.f_Clear(); } // C
	void a22() { CState l; fg_PartPart(l, mp_State).m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void a23() { CState l; CState l2; fg_PartPart(l, l2).m_Items.f_Clear(); } // C the function's own
	void a24() { fg_PartReach(mp_State, mp_State2).m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorEntries(Destroy) CMap mp_Map; DMibActorEntries(Destroy) CMap mp_Map2; CMap mp_Free;
	void a25() { fg_PartPartM(mp_Map, mp_Free).f_Clear(); } // W the collection itself, the first
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_PartPartM', whose parameter '_a', {{.*}}
	void a26() { fg_PartPartM(mp_Free, mp_Map).f_Clear(); } // W the second
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_PartPartM', whose parameter '_b', {{.*}}
	DMibActorPhase(Destroy) void a27() { fg_PartPartM(mp_Map, mp_Map2).f_Clear(); } // W only that the parameters declare nothing of the entries
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_PartPartM', whose parameter '_a', {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'mp_Map2' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_PartPartM', whose parameter '_b',{{.*}}
	DMibActorPhase(Destroy) void a28(CApp &_o) { fg_PartPartM(mp_Map, _o.mp_pOther->m_Items).f_Clear(); } // W the second is another object's
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_PartPartM', whose parameter '_a', {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: 'm_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_PartPartM', whose parameter '_b',{{.*}}
	DMibActorPhase(Destroy) void a29() { fg_PartReachM(mp_Map, mp_Map2).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_PartReachM', whose parameter '_a',{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'mp_Map2' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_PartReachM', whose parameter '_b'{{.*}}
	void a18() { mp_Slot.f_PartPart(mp_State).m_Items.f_Clear(); } // W outside of the phase
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};
struct CDeep { CState m_s; CState m_s2; CState *m_pO;
	PART CState &d01() { return fg_PartReach(m_s, m_s2); } // W the function's own word: the other source is only reachable
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'd01' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CState &d02() { return fg_PartPart(m_s, m_s2); } // C
	PART CState &d03() { return fg_PartPart(m_s, *m_pO); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'd03' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	REACH CState &d04() { return fg_PartReach(m_s, m_s2); } // C
	REACH CState &d05() { return fg_PartReach(m_s, *m_pO); } // C reached from it
	PART CState &d06() { return fg_PartKey(m_s, *m_pO); } // C
	PART CState &d07(REACH CState &_r) { return fg_PartReach(m_s, _r); } // C each source is one that this one declares
};
