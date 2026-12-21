// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
void f_2() { CD L; CShared p(new CSlot); auto q = p; q->m_p = &L; } // C [7.6.3] shared by two locals
void f_3() { CD L; CShared p(new CSlot); CHolder H; H.m_p = p; p->m_p = &L; } // C [7.6.3] a member of a local that stays
