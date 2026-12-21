// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A closure given, itself or its address, to an UNDECLARED parameter by reference or pointer to const is in place only with
// KeptConstParameters on, where the callee's body is checked not to keep it; with the option off it leaves (R55, C3).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
template <typename tf_F> void fg_Visit(tf_F const &_f);
template <typename tf_F> void fg_VisitPointer(tf_F const *_pf);
template <typename tf_F> void fg_VisitChangeable(tf_F &_f);
template <typename tf_F> void fg_VisitKeeps(DMibKeepsArgument tf_F const &_f);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	void f_11() { auto &r = mp_M; auto f = [&r] { (void)r.f_FindEqual(1); }; fg_VisitChangeable(f); } // W [3.2.4] not to const
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:43: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:43: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
	void f_12() { auto &r = mp_M; fg_VisitKeeps([&r] { (void)r.f_FindEqual(1); }); } // W [3.2.4] declared to keep it
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:48: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
	DMibActorPhase(Destroy) void fp_1() { fg_Visit([this] { mp_M.f_Clear(); }); } // C [5.3.1] in the phase either way
};
