// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// The body of a function of the destroy or the construct family isn't judged for what its first parameter designates, of a
// flag's holder as of a collection's (N10): each call is the event. Here the functions are user code, so their bodies are read.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CFlagged { DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false; };
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
inline void *operator new(decltype(sizeof(0)), void *_pWhere) noexcept { return _pWhere; }
namespace std
{
	template <typename t_CType> void destroy_at(t_CType *_p) { _p->~t_CType(); } // C [5.5.9]
	template <typename t_CType, typename ...tp_CArgs> t_CType *construct_at(t_CType *_p, tp_CArgs &&...p_Args) { return ::new ((void *)_p) t_CType(static_cast<tp_CArgs &&>(p_Args)...); } // C [5.5.9]
}
void fg_Instantiate() { CFlagged Flagged; CState State; std::destroy_at(&Flagged); std::construct_at(&Flagged); std::destroy_at(&State); std::construct_at(&State); } // C [5.3.9] own storage
