// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A closure kept by a local holder that stays local is in place for EVERY rule: its body is the function's, with the
// function's authority, and its captures leave nowhere; where the holder leaves, the closure leaves (R55, C15).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
using CKeyMap = NMib::NContainer::TCMap<NMib::NStr::CStr, int>;
using FFn = NMib::NFunction::TCFunction<void ()>;
struct CParams { CParams(DMibKeepsArgument FFn const &_f); CParams(CParams const &); ~CParams(); void f_Set(DMibKeepsArgument FFn const &_f); int f_Run() const; FFn m_f; };
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	DMibActorEntries(Destroy, Owner) CKeyMap mp_O;
	CParams *mp_pParams = nullptr;
	CApp() { CParams Params([this] { mp_M.f_Clear(); }); (void)Params.f_Run(); } // C [3.2.11] the constructor's code
	DMibActorPhase(Destroy) void fp_1() { CParams Params([this] { mp_M.f_Clear(); }); (void)Params.f_Run(); } // C [3.2.11]
	void f_21() { auto &r = mp_M; CParams Params([&r] { (void)r.f_FindEqual(1); }); mp_pParams = new CParams(Params); } // W [3.2.11]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
	CParams f_22() { auto &r = mp_M; CParams Params([&r] { (void)r.f_FindEqual(1); }); return Params; } // W [3.2.11] returned
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
	void f_23() { CParams Params([this] { mp_M.f_Clear(); }); (void)Params.f_Run(); } // W [3.3.1] in place: the removal is the function's
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:40: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:40: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
	void f_24() { auto Cleanup = g_OnScopeExit / [this] { mp_M.f_Clear(); }; } // W [3.3.1]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:56: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:56: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
};
