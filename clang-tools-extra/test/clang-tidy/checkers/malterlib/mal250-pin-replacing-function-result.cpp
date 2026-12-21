// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// DMibReplacesHeldValue says nothing of the result (R48): what a replacing function gives is a part of its object only when it
// declares DMibReturnsPart() too, and each call of it is a holder event either way.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
template <typename T> struct TCOpt
{
	T m_V;
	DMibReplacesHeldValue T &f_Renew() { m_V = T(); return m_V; }
	DMibReplacesHeldValue DMibReturnsPart() T &f_RenewPart() { m_V = T(); return m_V; }
	DMibReplacesHeldValue DMibReturnsPart() T &f_RenewOther() { m_V = T(); return *ms_pOther; } // W [6.4.11] verified as any declared result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:80: warning: 'f_RenewOther' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, wh{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:80: warning: 'f_RenewOther' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, wh{{.*}}
	static T *ms_pOther;
};
struct CApp : CPhaseActor
{
	TCOpt<CState> mp_O;
	DMibActorPhase(Destroy) void fp_1() { mp_O.f_RenewPart().m_Items.f_Clear(); } // C [6.4.11] a part of the own object
	DMibActorPhase(Destroy) void fp_2() { mp_O.f_Renew(); } // C [5.5.11] the event has authority
	DMibActorPhase(Destroy) void fp_21() { mp_O.f_Renew().m_Items.f_Clear(); } // W [6.4.11] any object, as the result isn't declared
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:41: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:41: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
	void f_22() { mp_O.f_RenewPart(); } // W [5.5.11]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_RenewPart' here without the authority of {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_RenewPart' here without the authority of {{.*}}
	void f_23() { TCOpt<CState> Local; Local.f_RenewPart(); Local.f_RenewOther(); } // C [5.3.9] own storage
};
