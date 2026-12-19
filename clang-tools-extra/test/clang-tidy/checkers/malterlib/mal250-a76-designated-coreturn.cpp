// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A `co_return` of braces with designators, `co_return {.m_A = 1}`, isn't refused as "a designated initializer of an
// array element": the subset walk doesn't go into the written operand, the syntactic form of the braces; what runs is
// the promise call, given the operand (its semantic form), which the lowering lowers. The root is analysed, so its
// removal is reported. W: reported; C: not.

#include "malterlib-actor-phase.h"

struct CResult { int m_A = 0; int m_B = 0; TCMap<int, int> *m_pItems = nullptr; };
struct CApp : CDistributedAppActor
{
	DMibActorEntries(Destroy) TCMap<int, int> mp_Items;
	TCFuture<CResult> f_Register()
	{
		mp_Items.f_Remove(1); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		co_return {.m_A = 1, .m_B = 2}; // C: analysed
	}
	TCFuture<CResult> f_Kept()
	{
		co_return {.m_pItems = &mp_Items}; // W: a changeable pointer to it returned (the designated element stored where the
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into the member 'm_pItems', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		// braces' semantic form says: the lowering took the syntactic form's designator before)
	}
	CResult f_Plain()
	{
		return {.m_A = 1}; // C
	}
};
