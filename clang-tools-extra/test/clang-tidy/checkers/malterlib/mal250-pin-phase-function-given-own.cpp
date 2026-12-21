// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// What a static or free phase function is given is the caller's own object, its own storage or a parameter of the caller's own
// phase function, whose own call was judged (N2, ruling R57); a constant condition chooses its arm (N11); a parameter by
// reference to const designates its object as one by value does (N12).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
DMibActorPhase(Destroy) void fg_ByValue(CState *_pThis) { _pThis->m_Items.f_Clear(); } // C [5.3.5]
DMibActorPhase(Destroy) void fg_ByConstReferenceDeclared(CState *const &_pThis);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CState mp_State;
	CApp *mp_pOther = nullptr;
	DMibActorPhase(Destroy) static void fs_Clear(CApp *_pThis) { _pThis->mp_M.f_Clear(); } // C [5.3.5]
	DMibActorPhase(Destroy) static void fs_GivesOn(CApp *_pThis) { fs_Clear(_pThis); } // C [5.3.5] its own parameter
	DMibActorPhase(Destroy) static void fs_GivesOnApp(CApp *_pApp) { fs_Clear(_pApp); } // C [5.3.5] whatever its name
	DMibActorPhase(Destroy) static void fs_GivesPart(CApp *_pApp) { fg_ByValue(&_pApp->mp_State); } // C [5.3.5] a part of it
	DMibActorPhase(Destroy) void fp_TrueOther() { auto *pLocal = this; fs_Clear(true ? mp_pOther : pLocal); } // W [2.1.9] the arm chosen is another object
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:78: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor'{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:78: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but is given another object here, which may not be in that phase [malterlib-actor-phase]
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:78: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor'{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:78: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but is given another object here, which may not be in that phase [malterlib-actor-phase]
	DMibActorPhase(Destroy) void fp_Either(bool _b) { auto *pLocal = this; fs_Clear(_b ? pLocal : mp_pOther); } // W [5.3.10]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:82: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor'{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:82: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but is given another object here, which may not be in that phase [malterlib-actor-phase]
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:82: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor'{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:82: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but is given another object here, which may not be in that phase [malterlib-actor-phase]
	DMibActorPhase(Destroy) void fp_Other() { fs_Clear(mp_pOther); fs_GivesOn(mp_pOther); } // W [5.3.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:53: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor'{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:53: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but is given another object here, which may not be in that phase [malterlib-actor-phase]
// CHECK-MESSAGES-OFF: :[[@LINE-3]]:76: warning: '_pThis' of the phase function 'fs_GivesOn', which may act on what it is given in that phase, is given here what isn't shown to be this acto{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-4]]:76: warning: 'fs_GivesOn' runs only in the Destroy phase of its actor, but is given another object here, which may not be in that phase [malterlib-actor-phase]
// CHECK-MESSAGES-KEPT: :[[@LINE-5]]:53: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor'{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-6]]:53: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but is given another object here, which may not be in that phase [malterlib-actor-phase]
// CHECK-MESSAGES-KEPT: :[[@LINE-7]]:76: warning: '_pThis' of the phase function 'fs_GivesOn', which may act on what it is given in that phase, is given here what isn't shown to be this acto{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-8]]:76: warning: 'fs_GivesOn' runs only in the Destroy phase of its actor, but is given another object here, which may not be in that phase [malterlib-actor-phase]
	DMibActorPhase(Destroy) static void fs_Repointed(CApp *_pThis) { _pThis = _pThis->mp_pOther; fs_Clear(_pThis); } // W [5.3.5] pointed elsewhere
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:104: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor'{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:104: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but is given another object here, which may not be in that phase [malterlib-actor-phase]
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:104: warning: '_pThis' of the phase function 'fs_Clear', which may act on what it is given in that phase, is given here what isn't shown to be this actor'{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:104: warning: 'fs_Clear' runs only in the Destroy phase of its actor, but is given another object here, which may not be in that phase [malterlib-actor-phase]
};
