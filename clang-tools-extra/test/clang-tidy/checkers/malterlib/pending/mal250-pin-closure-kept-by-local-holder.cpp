// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
	void f_1() { auto &r = mp_M; CParams Params([&r] { (void)r.f_FindEqual(1); }); (void)Params.f_Run(); } // C [3.2.11] the capture leaves nowhere
	void f_2() { auto ID = fg_RandomID(mp_O); mp_O[ID]; auto Cleanup = g_OnScopeExit / [&] { mp_O.f_Remove(ID); }; } // C [3.2.11] a scope exit's guard: the entry this call added
	CApp(int) { CParams Params([this] { mp_M.f_Clear(); }); mp_pParams = new CParams(Params); } // W [3.2.11] a copy of the holder is stored
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}mp_M{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_M{{.*}}
};
