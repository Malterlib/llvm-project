// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The parameter of a closure that no call in the body gives anything (the closure is only given to a function whose body isn't
// read) is any object: a parameter of what calls it, judged by its own type and declarations. So a holder's collection has no
// authority there, in a phase function neither.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
void fg_WithState(DMibRunsGivenFunctionInPlace TCFunction<void (CState &)> const &_f);
void fg_WithMap(DMibRunsGivenFunctionInPlace TCFunction<void (CMap &)> const &_f);
void fg_WithName(DMibRunsGivenFunctionInPlace TCFunction<void (char const *)> const &_f);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	DMibStaticStorage char const *mp_pName = "";
	CMap *mp_pMap = nullptr;
	void f_Clears() { fg_WithState([](CState &_State) { _State.m_Items.f_Clear(); }); } // W [3.3.6]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:54: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:54: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
	void f_Assigns() { fg_WithState([](CState &_State) { _State = CState(); }); } // W [3.3.6]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:55: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:55: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
	DMibActorPhase(Destroy) void fp_Clears() { fg_WithState([](CState &_State) { _State.m_Items.f_Clear(); }); } // W [3.3.6] any object, not the actor's
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:79: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:79: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
	DMibActorPhase(Destroy) void fp_Named() { auto f = [](CState &_State) { _State.m_Items.f_Clear(); }; fg_WithState(f); } // W [3.3.6]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:74: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:74: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
	void f_Reads() { fg_WithState([](CState &_State) { (void)_State.m_Items.f_FindEqual(1); }); } // C [3.3.6]
	void f_Plain() { fg_WithMap([](CMap &_Map) { _Map.f_Clear(); }); } // C [3.3.6] its type and declaration name no annotated collection
	void f_KeepsPlain() { fg_WithMap([this](CMap &_Map) { mp_pMap = &_Map; }); } // C [3.3.6]
	void f_StoresName() { fg_WithName([this](char const *_pName) { mp_pName = _pName; }); } // W [3.3.6] not declared static
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:76: warning: 'mp_pName' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:76: warning: '_pName' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:76: warning: 'mp_pName' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only {{.*}}
	void f_OwnBeside() { fg_WithMap([this](CMap &_Map) { (void)_Map; mp_M.f_Clear(); }); } // W [3.3.1] the body is the function's
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:67: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
	DMibActorPhase(Destroy) void fp_OwnBeside() { fg_WithMap([this](CMap &_Map) { (void)_Map; mp_M.f_Clear(); }); } // C [3.3.1]
};
