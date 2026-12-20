// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A class no list names, made with the
// holder's class, holds one when its layout can: a data member, a base, an owner, an array, a pointer or reference to
// one, storage that can hold anything, a class declared only. A holder that is the base of the object of generic code:
// reported. (An array of the holder: at the call.)
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
template <typename t_CType>
struct TCDerived_L : t_CType
{
	void f_Reset() { static_cast<t_CType &>(*this) = t_CType{}; } // C [switch R3 D7]
};
template <typename t_CType>
struct TCArray_L
{
	t_CType m_Items[2];
	void f_Reset() { m_Items[1] = t_CType{}; }
};
struct CH_L { DMibActorEntries(Destroy) TCMap<int, int> m_M; };
struct CA_L : CActor
{
	TCDerived_L<CH_L> mp_D;
	TCArray_L<CH_L> mp_A;
	void f_Run() { mp_D.f_Reset(); } // W [impl88 LB1: the holder's base holds the annotated member by value; unreported before]
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Reset' here without the authority of those phases on its own object (names rule N2)
	void f_RunArray() { mp_A.f_Reset(); } // W [impl80: the coordinator's decision, a replacement judged at the call by declaration (holderReplacingNames), its body not read]
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Reset' here without the authority of those phases on its own object (names rule N2)
};
