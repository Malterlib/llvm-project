// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The forms of a review of the walk head. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-not-given-back.h"
using CMap = TCMap<int, int>; template <typename T> T &&fg_Mv(T &_x) { return static_cast<T &&>(_x); } struct CD { int m_V; }; inline int g_n;
struct CKeeper { CKeeper(); template <typename tf_F> CKeeper(DMibKeepsArgument tf_F &&_f); CKeeper(CKeeper const &); CKeeper(CKeeper &&); CKeeper &operator = (CKeeper const &); ~CKeeper(); bool f_IsSet() const; void *m_p; }; struct CUnd { template <typename tf_F> CUnd(tf_F &&_f); ~CUnd(); void *m_p; }; extern CKeeper g_K; void fg_TakeConst(CKeeper const &_K); inline void fg_Copies(CKeeper const &_K) { static CKeeper s_K = _K; (void)s_K; }
inline void a1() { CD L; CKeeper K([&L] { g_n = L.m_V; }); } // C local
inline void a2() { CD L; CKeeper K([&L] { g_n = L.m_V; }); g_K = K; } // C|W known (right: W|W) leaves
// CHECK-MESSAGES-ON: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
inline void a3() { CD L; auto l = [&L] { g_n = L.m_V; }; CKeeper K(l); g_K = K; } // C|W known (right: W|W) named, leaves
// CHECK-MESSAGES-ON: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
inline void a4() { CD L; auto l = [&L] { g_n = L.m_V; }; CKeeper K(l); } // C named, stays
inline void a5() { CD L; auto l = [&L] { g_n = L.m_V; }; CKeeper K(l); fg_Copies(K); } // C|W known (right: W|W) named, given
// CHECK-MESSAGES-ON: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
inline void a6() { CD L; CUnd K([&L] { g_n = L.m_V; }); } // C|C known (right: W|W) undeclared
inline void a7() { CD L; CKeeper K([&L] { g_n = L.m_V; }); fg_Copies(K); } // C|W known (right: W|W) given
// CHECK-MESSAGES-ON: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct CB1 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; CB1() { auto l = [this] { mp_M.f_Clear(); }; mp_K = CKeeper(l); } }; // W named, a member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:120: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:120: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct CB2 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; CB2() { auto l = [this] { mp_M.f_Clear(); }; CKeeper K(l); g_K = K; } }; // C|C known (right: W|W) named, a global
struct CB3 : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; CB3() { auto l = [this] { mp_M.f_Clear(); }; g_K = CKeeper(l); } }; // W named, a global
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:120: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:120: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
