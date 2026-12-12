// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs

// Assignment 76 (the real-code edit audit's A23, CloudManager_Protocol.cpp:459): a `co_return` of braces with
// designators, `co_return {.m_A = 1}`, was refused ("a designated initializer of an array element") because the subset
// walk went into the written operand, the syntactic form of the braces; what runs is the promise call, given the
// operand (its semantic form), which the lowering lowers. The root is analysed now, so the rows report its removal
// (the audit's :333, before only the walk's). W: reported; C: not.

#include "malterlib-actor-phase.h"

struct CResult { int m_A = 0; int m_B = 0; TCMap<int, int> *m_pItems = nullptr; };
struct CApp : CDistributedAppActor
{
	DMibActorEntries(Destroy) TCMap<int, int> mp_Items;
	TCFuture<CResult> f_Register()
	{
		mp_Items.f_Remove(1); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_Register'{{.*}}
		co_return {.m_A = 1, .m_B = 2}; // C: analysed
	}
	TCFuture<CResult> f_Kept()
	{
		co_return {.m_pItems = &mp_Items}; // W: a changeable pointer to it returned (the designated element stored where the
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_Kept'{{.*}}
		// braces' semantic form says: the lowering took the syntactic form's designator before)
	}
	CResult f_Plain()
	{
		return {.m_A = 1}; // C
	}
};
