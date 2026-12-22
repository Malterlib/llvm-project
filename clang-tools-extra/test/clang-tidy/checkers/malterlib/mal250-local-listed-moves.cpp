// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', MoveFunctions: '::NProject::fg_Move', ForwardFunctions: '::NProject::fg_Forward', ExchangeFunctions: '::NProject::fg_Exchange', SwapFunctions: '::NProject::fg_Swap'}}" -- -I %S/Inputs

// A project's own move, forward, exchange and swap functions, of a namespace of its own, are what the options list
// (MoveFunctions, ForwardFunctions, ExchangeFunctions, SwapFunctions: here `::NProject::fg_Move` ..., qualified): ONE
// predicate for each, read by every rule, so they act as the framework's do. A move alone moves nothing (D8); what is
// made of it (a move construction or assignment from it) is the event; a forward keeps the designation of its argument
// (D15); a swap and an exchange act on what they are given. A function that no list names is a boundary.
#include "malterlib-actor-phase.h"
using CMap = NMib::NContainer::TCMap<int, int>;
namespace NProject
{
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
	template <typename t_CType>
	t_CType &&fg_Forward(t_CType &_Value);
	template <typename t_CType, typename t_CNew>
	t_CType fg_Exchange(t_CType &_Value, t_CNew &&_New);
	template <typename t_CType>
	void fg_Swap(t_CType &_Left, t_CType &_Right);
	template <typename t_CType>
	t_CType &&fg_Hand(t_CType &_Value);
}
using NProject::fg_Move;
struct CApp : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CMap mp_Other;

	void f_MoveAlone() { auto &&rMoved = fg_Move(mp_M); (void)rMoved; } // C: the call alone moves nothing
	void f_MoveOut() { mp_Other = fg_Move(mp_M); } // W: moved from
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_M' is declared to lose entries only in Destroy, but it is moved from here without the authority of those phases on its own object (names rule N1e)
	void f_MoveConstruct() { auto Taken = fg_Move(mp_M); } // W: moved from
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_M' is declared to lose entries only in Destroy, but it is moved from here without the authority of those phases on its own object (names rule N1e)
	void f_Forward() { NProject::fg_Forward(mp_M).f_Clear(); } // W: the forward keeps the designation of its argument
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_Swap() { NProject::fg_Swap(mp_M, mp_Other); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_M' is declared to lose entries only in Destroy, but it is swapped here without the authority of those phases on its own object (names rule N1e)
	void f_Exchange() { auto Old = NProject::fg_Exchange(mp_M, CMap()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_M' is declared to lose entries only in Destroy, but it is exchanged here without the authority of those phases on its own object (names rule N1e)
	void f_Unlisted() { NProject::fg_Hand(mp_M); } // W: a function no list names is a boundary
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Hand', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) void fp_Phase()
	{
		auto &&rMoved = fg_Move(mp_M);
		(void)rMoved; // C
		mp_Other = fg_Move(mp_M); // C
		auto Taken = fg_Move(mp_M); // C
		NProject::fg_Forward(mp_M).f_Clear(); // C
		NProject::fg_Swap(mp_M, mp_Other); // C
		auto Old = NProject::fg_Exchange(mp_M, CMap()); // C
	}
};
