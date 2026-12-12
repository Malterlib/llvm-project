// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs

// Assignment 75 (the coordinator's decision LIM-4 on the definition audit): a class no list names, made with the
// holder's class, holds one when its layout can: a data member, a base, an owner, an array, a pointer or reference to
// one, storage that can hold anything, a class declared only. A holder that is the base of the object of generic code:
// reported. (Today in the member function's body, by both engines: the body of a class template's member function is
// verified; the coordinator's X1+X4 moves such a change to the call, which this layout then decides. An array of the
// holder: the rows at the call, the walk in the body.)
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
template <typename t_CType>
struct TCDerived_L : t_CType
{
	void f_Reset() { static_cast<t_CType &>(*this) = t_CType{}; }
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_M' is declared to lose entries only in Destroy, but is changed here in 'f_Reset'{{.*}}
};
template <typename t_CType>
struct TCArray_L
{
	t_CType m_Items[2];
	void f_Reset() { m_Items[1] = t_CType{}; }
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_M' is declared to lose entries only in Destroy, but is changed here in 'f_Reset'{{.*}}
};
struct CH_L { DMibActorEntries(Destroy) TCMap<int, int> m_M; };
struct CA_L : CActor
{
	TCDerived_L<CH_L> mp_D;
	TCArray_L<CH_L> mp_A;
	void f_Run() { mp_D.f_Reset(); } // W
	void f_RunArray() { mp_A.f_Reset(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_M' is declared to lose entries only in Destroy, but is changed here in 'f_RunArray'{{.*}}
};
