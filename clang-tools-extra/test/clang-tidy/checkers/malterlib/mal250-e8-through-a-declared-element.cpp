// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// An element of an array of pointers declared DMibStaticStorage points to what has static storage; what is read THROUGH the
// pointer an element holds isn't declared so. Marks: // W wrong, // C correct.
#include "malterlib-concurrency.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CE { int m_i; }; struct CRow { DMibStaticStorage CE *const *m_ap[2]; DMibStaticStorage CE const *m_ac[2]; };
struct CAp : CActor
{
	NMib::NContainer::TCMap<int, CE> mp_M; NMib::NContainer::TCMap<int, CRow> mp_R; TCFuture<int> fg_W();
	DMibStaticStorage CE *const *mp_ap[2] = {}; DMibStaticStorage CE *const *mp_app[2][2] = {}; DMibStaticStorage CE const *mp_a2[2][2] = {}; DMibStaticStorage CE *const *mp_pT = nullptr; DMibStaticStorage CE const *mp_aC[2] = {};
	TCFuture<int> w01() { CE *p = mp_ap[0][1]; co_await fg_W(); co_return p->m_i; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'p' refers into the data of the actor and is used after a suspension, during which ot{{.*}}
	TCFuture<int> w02(int i, int j) { CE *p = mp_ap[i][j]; co_await fg_W(); co_return p->m_i; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'p' refers into the data of the actor and is used after a suspension, during which ot{{.*}}
	TCFuture<int> w03() { CE *p = mp_app[0][1][1]; co_await fg_W(); co_return p->m_i; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'p' refers into the data of the actor and is used after a suspension, during which ot{{.*}}
	TCFuture<int> w04() { CE &r = *mp_ap[0][1]; co_await fg_W(); co_return r.m_i; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'r' refers into the data of the actor and is used after a suspension, during which ot{{.*}}
	TCFuture<int> w05() { CE *p = mp_R[1].m_ap[0][1]; co_await fg_W(); co_return p->m_i; } // W an entry's
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'p' refers into the data of the actor and is used after a suspension, during which ot{{.*}}
	TCFuture<int> w06() { CE *p = 1[mp_ap[0]]; co_await fg_W(); co_return p->m_i; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'p' refers into the data of the actor and is used after a suspension, during which ot{{.*}}
	TCFuture<int> w07() { CE *p = (mp_ap[0])[1]; co_await fg_W(); co_return p->m_i; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'p' refers into the data of the actor and is used after a suspension, during which ot{{.*}}
	TCFuture<int> w08() { CE *p = mp_pT[1]; co_await fg_W(); co_return p->m_i; } // W by the single pointer
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'p' refers into the data of the actor and is used after a suspension, during which ot{{.*}}
	TCFuture<int> c01() { CE const *p = mp_aC[1]; co_await fg_W(); co_return p->m_i; } // C the element itself
	TCFuture<int> c02() { CE const *p = mp_a2[1][1]; co_await fg_W(); co_return p->m_i; } // C of an array of arrays
	TCFuture<int> c03() { CE const *p = (mp_a2[1])[1]; co_await fg_W(); co_return p->m_i; } // C
	TCFuture<int> c04() { CE const *p = 1[mp_aC]; co_await fg_W(); co_return p->m_i; } // C
};
