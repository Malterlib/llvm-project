// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// LB3: an iterator of the annotated collection given to ANOTHER kind of container's function (a vector's f_Insert takes
// `t_CData const &` and keeps a copy of it): a copy of the iterator can remove, so it is a boundary (section 10, "Iterators
// and views at a boundary"): a lost annotation at the argument. Given to its own container's function (`mp_M.f_Remove`)
// it is that call, judged as the call on the container. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using CMap = NMib::NContainer::TCMap<int, int>;
namespace NIntoContainer
{
	template <typename t_CData>
	struct TCVector
	{
		t_CData &f_Insert(t_CData const &_Data);
		t_CData &operator [] (int _Index);
		int f_GetLen() const;
	};
}
struct CApp : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	void f_Insert() { auto It = mp_M.f_GetIterator(); NIntoContainer::TCVector<decltype(It)> V; V.f_Insert(It); } // W: another kind of container keeps a copy
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Data', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_Local() { auto It = mp_M.f_GetIterator(); auto Copy = It; (void)Copy; } // C: a copy into a local is followed
	void f_Compare() { auto It = mp_M.f_GetIterator(); (void)(bool)It; } // C
	DMibActorPhase(Destroy) void fp_InPhase() { auto It = mp_M.f_GetIterator(); NIntoContainer::TCVector<decltype(It)> V; V.f_Insert(It); } // W: a lost annotation is one in the phases too
// CHECK-MESSAGES: :[[@LINE-1]]:131: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Data', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
};
