// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The address of a closure given to an UNDECLARED parameter by pointer to const leaves in both option states, as by a reference:
// the closure can be copied out of it (R168 (a)). With KeptConstParameters on a parameter declared not to give it back is a use in place.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#include "malterlib-runs-in-place.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
template <typename tf_F> void fg_VisitPointer(tf_F const *_pf);
template <typename tf_F> void fg_LookPointer(DMibNotGivenBack tf_F const *_pf);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	void f_3() { auto &r = mp_M; auto f = [&r] { (void)r.f_FindEqual(1); }; fg_VisitPointer(&f); } // W [3.2.4]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later{{.*}}
	void f_4() { auto &r = mp_M; auto f = [&r] { (void)r.f_FindEqual(1); }; fg_LookPointer(&f); } // W(OFF) [2.1.7a]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later{{.*}}
};
