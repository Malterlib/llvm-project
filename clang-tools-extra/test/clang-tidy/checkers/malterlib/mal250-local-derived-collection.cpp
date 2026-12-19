// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A collection class derived from the annotated container model: its removing member belongs to the BASE, so the call's
// object is the collection converted to its base. A view of the collection held in a local reference or pointer, a cast
// of it, a conditional of it, is the collection through that conversion: the same reports as the direct call, with the
// authority of the phases inside. (A result by reference is the function's own: the return is reported.) `// W` reported,
// `// C` clean.
#include "malterlib-actor-phase.h"
namespace NPh
{
	template <typename t_CKey>
	struct TCSet : NMib::NContainer::TCMap<t_CKey, int>
	{
	};
}
using CBase = NMib::NContainer::TCMap<int, int>;
struct CApp : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) NPh::TCSet<int> mp_S;
	DMibActorEntries(Destroy) CBase mp_T;

	void f_Direct() { mp_S.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_S' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_Ref() { auto &rS = mp_S; rS.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_S' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_RefTyped() { NPh::TCSet<int> &rS = mp_S; rS.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_S' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_RefBase() { CBase &rS = mp_S; rS.f_Clear(); } // W: bound to the base
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_S' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_Ptr() { auto *pS = &mp_S; pS->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'mp_S' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_PtrBase() { CBase *pS = &mp_S; pS->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_S' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_CastRef() { static_cast<CBase &>(mp_S).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_S' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_CastLocal() { auto &rS = static_cast<CBase &>(mp_S); rS.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'mp_S' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_CastPtr() { auto *pS = static_cast<CBase *>(&mp_S); pS->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_S' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_Cond(bool _b) { auto &rS = _b ? mp_S : mp_S; rS.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_S' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_Const() { NPh::TCSet<int> const &rS = mp_S; const_cast<NPh::TCSet<int> &>(rS).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_S' is declared to lose entries only in Destroy, but the const of a view of it is cast away here (names rule N1f)
	void f_Map() { auto &rT = mp_T; rT.f_Clear(); } // W: the same of the collection that is the base itself
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_T' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibReturnsPart() NPh::TCSet<int> &fp_Part() { return mp_S; } // W: a result that leaves undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_S' is declared to lose entries only in Destroy, but it is returned here by 'fp_Part', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_Result() { fp_Part().f_Clear(); } // C: judged at the return

	DMibActorPhase(Destroy) void fp_Phase(bool _b)
	{
		mp_S.f_Clear(); // C
		auto &rS = mp_S;
		rS.f_Clear(); // C
		NPh::TCSet<int> &rTyped = mp_S;
		rTyped.f_Clear(); // C
		auto *pS = &mp_S;
		pS->f_Clear(); // C
		static_cast<CBase &>(mp_S).f_Clear(); // C
		auto &rCast = static_cast<CBase &>(mp_S);
		rCast.f_Clear(); // C
		auto &rCond = _b ? mp_S : mp_S;
		rCond.f_Clear(); // C
		fp_Part().f_Clear(); // C: the own object's part
	}
};
