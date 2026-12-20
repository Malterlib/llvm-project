// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// LB4 / LB5: a local reference to the collection (`auto &rM = mp_M;`) is the collection: converting its address to a
// changeable `void *`, or taking a base-class pointer from it and giving that by reference to a parameter that doesn't
// declare DMibActorEntries, is reported as the direct forms are (2(f), 2(d)). The const-view verdict of a conversion is of
// the converted expression's own type, not of the formation of the reference it is bound through: a conversion of what
// isn't const by its type is no const view. A conversion to a pointer to const stays a const view. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using CMap = NMib::NContainer::TCMap<int, int>;
namespace NThroughRef
{
	template <typename t_CKey>
	struct TCSet : CMap
	{
	};
}
void fg_TakeRef(CMap *const &_pMap);
struct CApp : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) NThroughRef::TCSet<int> mp_M;
	void f_VoidDirect() { void *pV = &mp_M; (void)pV; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'mp_M' is declared to lose entries only in Destroy, but it is converted here (BitCast) (names rule N1f)
	void f_VoidRef() { auto &rM = mp_M; void *pV = &rM; (void)pV; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but it is converted here (BitCast) (names rule N1f)
	void f_VoidConstRef() { auto &rM = mp_M; void const *pV = &rM; (void)pV; } // C: a const view
	void f_BaseRef() { auto &rM = mp_M; CMap *pB = &rM; fg_TakeRef(pB); } // W: given to a parameter that doesn't declare it
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_TakeRef', whose parameter '_pMap', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_BaseDirect() { CMap *pB = &mp_M; fg_TakeRef(pB); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_TakeRef', whose parameter '_pMap', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) void fp_InPhase() { auto &rM = mp_M; void *pV = &rM; (void)pV; } // W: converted in the phases too
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'mp_M' is declared to lose entries only in Destroy, but it is converted here (BitCast) (names rule N1f)
};
