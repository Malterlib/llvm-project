// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A holder event is on the object the expression designates, by its static type: an assignment through a base replaces the base
// part, an event when that part is a holder.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CFlags { DMibActorPhaseFlag(Destroy) bool m_bDone = false; };
struct CPlainBase { int m_n = 0; };
struct CMore : CPlainBase, CState { int m_More = 0; };
struct CDeeper : CMore { };
struct CFlagsMore : CFlags { int m_More = 0; };
void fg_Swap(CState &_Left, CState &_Right);
struct CApp : CPhaseActor
{
	CMore mp_More;
	CDeeper mp_Deeper;
	CFlagsMore mp_Flags;
	CMore *mp_pOther = nullptr;
	void f_1() { static_cast<CState &>(mp_More) = CState(); } // W [5.5.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
	void f_2() { CState &r = mp_More; r = CState(); } // W [5.5.3] a reference to the base
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:36: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:36: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
	void f_3() { mp_More.CState::operator = (CState()); } // W [5.5.3] the base's operator named
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
	void f_4() { CState *p = &mp_Deeper; *p = CState(); } // W [5.5.3] two levels
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:39: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:39: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
	void f_5() { CState Taken = fg_Move(static_cast<CState &>(mp_More)); (void)Taken; } // W [5.5.3] moved out as its base
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:30: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:30: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own {{.*}}
	void f_6(CState const &_Other) { static_cast<CState &>(mp_More) = _Other; } // W [5.5.3] a copy replaces it too
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:35: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:35: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
	void f_7() { fg_Swap(mp_More, mp_Deeper); } // W [5.5.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is swapped here without the authority of those phases on its own ob{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is swapped here without the authority of those phases on its own ob{{.*}}
	void f_8() { static_cast<CFlags &>(mp_Flags) = CFlags(); } // W [5.5.3] a flag's holder
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:15: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:15: warning: assigning the object overwrites 'm_bDone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on i{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:15: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags) [malterlib-actor-phase]
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:15: warning: assigning the object overwrites 'm_bDone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on i{{.*}}
	void f_9() { static_cast<CPlainBase &>(mp_More) = CPlainBase(); } // C [5.5.3] that part is no holder
	void f_10() { CPlainBase &r = mp_Deeper; r = CPlainBase(); r.m_n = 1; } // C [5.5.3]
	void f_11() { CMore Local; static_cast<CState &>(Local) = CState(); } // C [5.3.9] own storage
	void f_12() { CState Copy = mp_More; (void)Copy; } // C [5.5.2] a copy of the base part
	DMibActorPhase(Destroy) void fp_1() { static_cast<CState &>(mp_More) = CState(); CState *p = &mp_Deeper; *p = CState(); } // C [5.5.3]
	DMibActorPhase(Destroy) void fp_2() { static_cast<CState &>(*mp_pOther) = CState(); } // W [5.3.8] any object
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
};
