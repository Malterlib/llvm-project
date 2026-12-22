// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A local keeper given by its address: authority and lifetime have one answer (R153). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
using CMap = TCMap<int, int>; struct CD { int m_V = 0; ~CD(); };
struct CKeeper { CKeeper(); template <typename tf_F> CKeeper(DMibKeepsArgument tf_F &&_f) { m_p = new auto(_f); } CKeeper(CKeeper const &); CKeeper &operator = (CKeeper const &); ~CKeeper(); void *m_p; }; extern CKeeper g_K;
void tp(CKeeper const *_p); void tr(CKeeper const &_f); CKeeper fp(CKeeper const *_p);
struct C1 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; C1() { CKeeper K([this] { mp_M.f_Clear(); }); tp(&K); } }; // W authority pointer, with the option off known false until 7.2.1g
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:105: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:105: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C2 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; C2() { CKeeper K([this] { mp_M.f_Clear(); }); g_K = fp(&K); } }; // W authority pointer result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:105: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:105: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C3 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; C3() { CKeeper K([this] { mp_M.f_Clear(); }); tr(K); } }; // C|W authority reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:105: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
void b1() { CD L; CKeeper K([&] { (void)L; }); tp(&K); } // C|W lifetime pointer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b2() { CD L; CKeeper K([&] { (void)L; }); g_K = fp(&K); } // C|W lifetime pointer result
// CHECK-MESSAGES-ON: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b3() { CD L; CKeeper K([&] { (void)L; }); tr(K); } // C|W lifetime reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b4() { CD L; CKeeper K; K = CKeeper([&] { (void)L; }); tp(&K); } // C|W lifetime assigned pointer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b5() { CD L; auto f = [&] { (void)L; }; CKeeper K(f); tp(&K); } // C|W lifetime named pointer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
