// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A closure given to a parameter whose result refers to it follows the result (R42): in place, its body judged as the
// function's with the function's authority, while the result stays local; where the result leaves, the closure leaves.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
template <typename t_F> struct TCExpr { TCExpr(DMibKeepsArgument t_F const &_f) : m_f(_f) {} int f_Get() const { return m_f(); } t_F m_f; };
template <typename tf_F> TCExpr<tf_F> fg_Expr(DMibReturnsPart() tf_F const &_f) { return TCExpr<tf_F>(_f); }
template <typename tf_F> tf_F &&fg_Same(DMibForwardsArgument tf_F &&_f) { return static_cast<tf_F &&>(_f); }
template <typename tf_F> void fg_Keep(DMibKeepsArgument tf_F const &_f);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	TCFunction<int ()> mp_f;
	DMibActorPhase(Destroy) void fp_1() { (void)fg_Expr([&] { mp_M.f_Clear(); return 1; }).f_Get(); } // C [3.2.8] the body has the function's authority
	void f_21() { auto &r = mp_M; mp_f = fg_Expr([&r] { return r.f_FindEqual(1) ? 1 : 0; }).m_f; } // W [3.2.8] a member of the result stored
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
	void f_22() { auto &r = mp_M; static auto s_Expr = fg_Expr([&r] { return r.f_FindEqual(1) ? 1 : 0; }); } // W [3.2.8] kept in a static
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:63: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:63: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
	auto f_23() { auto &r = mp_M; return fg_Expr([&r] { return r.f_FindEqual(1) ? 1 : 0; }); } // W [3.2.8] returned
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
	void f_24() { auto &r = mp_M; fg_Keep(fg_Expr([&r] { return r.f_FindEqual(1) ? 1 : 0; })); } // W [3.2.8] given to what keeps it
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:50: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:50: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare {{.*}}
	void f_25() { (void)fg_Expr([&] { mp_M.f_Clear(); return 1; }).f_Get(); } // W [3.3.1] in place: the removal is the function's
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:36: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:36: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
	CApp(int) { mp_f = fg_Expr([&] { mp_M.f_Clear(); return 1; }).m_f; } // W [5.3.2] the closure leaves the constructor
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:35: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:35: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
};
