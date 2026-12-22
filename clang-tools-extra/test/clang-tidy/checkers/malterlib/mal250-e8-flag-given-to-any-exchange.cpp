// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// An object with the flag of a phase given to a swap or an exchange is overwritten: reported for every function of the name, also
// one that the options, which name `::NMib::fg_Swap` and `::std::swap`, don't list. Marks: // W wrong, // C correct.
#include "malterlib-actor-phase.h"
namespace NX { template <typename T> void swap(T &_a, T &_b); template <typename T> void fg_Swap(T &_a, T &_b); template <typename T, typename U> T exchange(T &_a, U &&_b); template <typename T, typename U> T fg_Exchange(T &_a, U &&_b); }
struct CApp : NMib::NConcurrency::CActor
{
	struct CS { DMibActorPhaseFlag(Destroy) bool m_bDown = false; };
	CS mp_S;
	void w01() { CS s; NX::swap(mp_S, s); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_bDown', the flag of a phase, which is only ever set to true, is held by what is sw{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:21: warning: assigning the object overwrites 'm_bDown', the flag of a phase, which is only ever se{{.*}}
	void w02() { CS s; NX::fg_Swap(mp_S, s); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_bDown', the flag of a phase, which is only ever set to true, is held by what is sw{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:21: warning: assigning the object overwrites 'm_bDown', the flag of a phase, which is only ever se{{.*}}
	void w03() { NX::exchange(mp_S, CS()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_bDown', the flag of a phase, which is only ever set to true, is held by what is ex{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:15: warning: assigning the object overwrites 'm_bDown', the flag of a phase, which is only ever se{{.*}}
	void w04() { NX::fg_Exchange(mp_S, CS()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_bDown', the flag of a phase, which is only ever set to true, is held by what is ex{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:15: warning: assigning the object overwrites 'm_bDown', the flag of a phase, which is only ever se{{.*}}
	bool c01() { return mp_S.m_bDown; } // C
};
