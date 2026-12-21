// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// What a static or free phase function is given is the caller's own object, its own storage or a parameter of the caller's own
// phase function, whose own call was judged (N2, ruling R57); a constant condition chooses its arm (N11); a parameter by
// reference to const designates its object as one by value does (N12).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
DMibActorPhase(Destroy) void fg_ByConstReference(CState *const &_pThis) { _pThis->m_Items.f_Clear(); } // C [5.3.5]
DMibActorPhase(Destroy) void fg_ByConstReferenceDeclared(CState *const &_pThis);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CState mp_State;
	CApp *mp_pOther = nullptr;
	DMibActorPhase(Destroy) void fp_GivesOn(CApp *_pApp) { fs_Clear(_pApp); } // C [5.3.5] a member phase function's
	DMibActorPhase(Destroy) void fp_True() { auto *pLocal = this; fs_Clear(true ? pLocal : mp_pOther); } // C [2.1.9] the arm chosen
	DMibActorPhase(Destroy) void fp_False() { auto *pLocal = this; fs_Clear(false ? mp_pOther : pLocal); } // C [2.1.9]
	DMibActorPhase(Destroy) void fp_ConstReference() { CState *p = &mp_State; fg_ByConstReferenceDeclared(p); } // C [5.3.5]
	static void fs_NoPhase(CApp *_pThis) { fs_Clear(_pThis); } // W [8.2.1] outside the phase
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}runs only in{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}runs only in{{.*}}
};
