// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A friend function has no authority of its own over the object: it needs a phase, as any function.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CApp;
struct CFriend { void f_Clear(CApp &_App); DMibActorPhase(Destroy) void fp_Clear(CApp &_App); };
struct CApp : CPhaseActor
{
	friend void fg_InClass(CApp &_App) { _App.mp_M.f_Clear(); } // W [5.3.11]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:39: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:39: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
	friend void fg_InClassHolder(CApp &_App) { _App.mp_State = CState(); } // W [5.3.11]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:45: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:45: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
	friend void operator << (CApp &_App, int _Key) { _App.mp_M.f_Remove(_Key); } // W [5.3.11] an operator
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:51: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:51: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases o{{.*}}
	friend void fg_InClassReads(CApp &_App) { (void)_App.mp_M.f_FindEqual(1); } // C [5.3.11]
	DMibActorPhase(Destroy) friend void fg_InClassPhase(CApp &_App) { _App.mp_M.f_Clear(); } // C [5.3.11] it runs in the phase; its calls are judged
	friend void fg_Outside(CApp *_pApp);
	friend struct CFriend;
	DMibActorPhase(Destroy) void fp_Calls() { fg_InClassPhase(*this); } // C [5.3.5]
	void f_Calls() { fg_InClassPhase(*this); } // W [8.2.1] outside the phase
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:19: warning: 'fg_InClassPhase' runs only in the Destroy phase of the actor, but is used here in 'f_Calls', which can run outside of it; use it only from {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:19: warning: 'fg_InClassPhase' runs only in the Destroy phase of the actor, but is used here in 'f_Calls', which can run outside of it; use it only from {{.*}}
	~CApp() { fg_InClass(*this); } // C [5.3.11] the holder crosses freely, the friend's body is judged
private:
	DMibActorEntries(Destroy) CMap mp_M;
	CState mp_State;
};
void fg_Outside(CApp *_pApp) { _pApp->mp_M.f_Clear(); } // W [5.3.11]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:32: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:32: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
void CFriend::f_Clear(CApp &_App) { _App.mp_M.f_Clear(); } // W [5.3.11] a friend class's member function
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:37: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:37: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
void CFriend::fp_Clear(CApp &_App) { _App.mp_M.f_Clear(); } // C [5.3.11]
