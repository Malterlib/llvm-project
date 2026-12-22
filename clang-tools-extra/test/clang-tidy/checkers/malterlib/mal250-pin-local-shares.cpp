// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// What a local shared owner made in this body owns is held by the locals that share it, when every owner of it stays local. An
// owner that a call gave may have others, and one whose copy leaves has: a view put into what it owns is kept outside.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
struct CSlot { CD const *m_p = nullptr; };
using CShared = NMib::NStorage::TCSharedPointer<CSlot>;
struct CHolder { CShared m_p; };
CShared fg_GetShared();
void fg_Look(CShared const &_p);
inline CShared g_pShared;
void f_1() { CD L; CShared p(new CSlot); p->m_p = &L; } // W as on the pushed head until the only-owner proof lands (R234)
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it {{.*}}
void f_4() { CD L; CShared p(new CSlot); p->m_p = &L; fg_Look(p); } // W [R197] a share can be taken; as on the pushed head until the only-owner proof lands (R234)
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it {{.*}}
void f_11() { CD L; auto p = fg_GetShared(); p->m_p = &L; } // W [7.6.3] a call gave it
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void f_12() { CD L; CShared p(new CSlot); p->m_p = &L; g_pShared = p; } // W [7.6.3] a copy leaves
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void f_13() { CD L; CShared p(new CSlot); g_pShared = p; p->m_p = &L; } // W [7.6.3] it left before
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
CShared f_14() { CD L; CShared p(new CSlot); p->m_p = &L; return p; } // W [7.6.3] returned
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void f_15() { CShared p(new CSlot); { CD L; p->m_p = &L; } } // W [7.5.2] an enclosing scope's
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it {{.*}}
void f_16() { CD L; CShared p(new CSlot); auto q = p; q->m_p = &L; g_pShared = fg_Move(p); } // W [7.6.3] one of the two leaves
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
CHolder f_17() { CD L; CShared p(new CSlot); CHolder H; H.m_p = p; p->m_p = &L; return H; } // W [7.6.3] the local that shares it is returned
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
