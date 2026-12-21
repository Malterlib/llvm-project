// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
	void f_1() { auto &r = mp_M; fg_Expr([&r] { return r.f_FindEqual(1) ? 1 : 0; }); } // C [3.2.8] the result ends with the expression: a reference to the collection captured in place
	void f_2() { auto &r = mp_M; (void)fg_Expr([&r] { return r.f_FindEqual(1) ? 1 : 0; }).f_Get(); } // C [3.2.8]
	void f_3() { auto &r = mp_M; auto Expr = fg_Expr([&r] { return r.f_FindEqual(1) ? 1 : 0; }); (void)Expr.f_Get(); } // C [3.2.8] a local that stays
	void f_4() { auto &r = mp_M; fg_Same([&r] { return r.f_FindEqual(1) ? 1 : 0; })(); } // C [3.2.8] forwarded and called
	CApp() { auto Expr = fg_Expr([&] { mp_M.f_Clear(); return 1; }); (void)Expr.f_Get(); } // C [3.2.8] the constructor's authority
};
