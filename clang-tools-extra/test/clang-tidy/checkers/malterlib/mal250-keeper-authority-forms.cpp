// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The forms of a review of the walk head. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
using CMap = TCMap<int, int>; template <typename T> T &&fg_Mv(T &_x) { return static_cast<T &&>(_x); }
struct CKeeper { CKeeper(); template <typename tf_F> CKeeper(DMibKeepsArgument tf_F &&_f); CKeeper(CKeeper const &); CKeeper(CKeeper &&); CKeeper &operator = (CKeeper const &); CKeeper &operator = (CKeeper &&); ~CKeeper(); bool f_IsSet() const; void f_Run(); template <typename tf_F> void f_Set(DMibKeepsArgument tf_F &&_f); void *m_p; };
struct CUnd { CUnd(); template <typename tf_F> CUnd(tf_F &&_f); ~CUnd(); void *m_p; }; struct CHas { CKeeper m_k; }; extern CKeeper g_K; extern CKeeper *g_pK; void fg_TakeConst(CKeeper const &_K); int fg_Int(int); inline int g_n;
inline void fg_Log(CKeeper const &_K) { g_n = _K.f_IsSet(); } inline bool fg_Same(CKeeper const &_A, CKeeper const &_B) { return &_A == &_B; } inline void fg_Copies(CKeeper const &_K) { static CKeeper s_K = _K; (void)s_K; } template <typename T> void fg_LogT(T const &_K) { g_n = _K.f_IsSet(); } void fg_TakeUnd(CUnd const &);
template <typename T> struct TCUniquePointer { T *m_p; TCUniquePointer(); explicit TCUniquePointer(T *); TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); T &operator * () const; T *operator -> () const; };
struct C_local : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_local() { CKeeper K([this] { mp_M.f_Clear(); }); } }; // C ctor local
struct C_const : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_const() { CKeeper K([this] { mp_M.f_Clear(); }); fg_TakeConst(K); } }; // C|W ctor const
// CHECK-MESSAGES-ON: :[[@LINE-1]]:129: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_log : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_log() { CKeeper K([this] { mp_M.f_Clear(); }); fg_Log(K); } }; // W ctor log
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:125: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:125: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_logT : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_logT() { CKeeper K([this] { mp_M.f_Clear(); }); fg_LogT(K); } }; // W ctor logT
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:127: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:127: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_same : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_same() { CKeeper K([this] { mp_M.f_Clear(); }); CKeeper J; (void)fg_Same(K, J); } }; // W ctor same
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:127: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:127: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_copies : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_copies() { CKeeper K([this] { mp_M.f_Clear(); }); fg_Copies(K); } }; // W ctor copies
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:131: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:131: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_member : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_member() { CKeeper K([this] { mp_M.f_Clear(); }); g_n = K.f_IsSet(); } }; // C ctor member
struct C_run : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_run() { CKeeper K([this] { mp_M.f_Clear(); }); K.f_Run(); } }; // C ctor run
struct C_heap : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_heap() { auto *p = new CKeeper([this] { mp_M.f_Clear(); }); (void)p; } }; // W ctor heap
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:139: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:139: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_heapg : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_heapg() { g_pK = new CKeeper([this] { mp_M.f_Clear(); }); } }; // W ctor heapg
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:138: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:138: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_heaplocal : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_heaplocal() { TCUniquePointer<CKeeper> p(new CKeeper([this] { mp_M.f_Clear(); })); (void)p; } }; // W|W known (right: C|C) ctor heaplocal
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:166: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:166: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_returned : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_returned() { auto m = [this] { CKeeper K([this] { mp_M.f_Clear(); }); return K; }; g_K = m(); } }; // W ctor returned
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:153: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:153: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_returned_nrv : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_returned_nrv() { auto m = [this]() -> CKeeper { return CKeeper([this] { mp_M.f_Clear(); }); }; g_K = m(); } }; // W ctor returned_nrv
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:179: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:179: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_moved_member : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_moved_member() { CKeeper K([this] { mp_M.f_Clear(); }); mp_K = fg_Mv(K); } }; // W ctor moved_member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_copied_member : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_copied_member() { CKeeper K([this] { mp_M.f_Clear(); }); mp_K = K; } }; // W ctor copied_member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:145: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:145: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_into_member : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_into_member() { mp_K.f_Set([this] { mp_M.f_Clear(); }); } }; // W ctor into_member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:142: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:142: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_assigned_member : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_assigned_member() { mp_K = [this] { mp_M.f_Clear(); }; } }; // W ctor assigned_member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:146: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:146: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_undeclared : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_undeclared() { CUnd K([this] { mp_M.f_Clear(); }); } }; // C|C known (right: W|W) ctor undeclared
struct C_undeclared_const : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_undeclared_const() { CUnd K([this] { mp_M.f_Clear(); }); fg_TakeUnd(K); } }; // C|C known (right: W|W) ctor undeclared_const
struct C_two : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_two() { CKeeper K([this] { mp_M.f_Clear(); }); CKeeper J = K; } }; // W ctor two, known false until 7.2.1g
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:125: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:125: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_two_const : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_two_const() { CKeeper K([this] { mp_M.f_Clear(); }); CKeeper J = K; fg_TakeConst(J); } }; // W ctor two_const, with the option off known false until 7.2.1g
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:137: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:137: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_two_copies : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_two_copies() { CKeeper K([this] { mp_M.f_Clear(); }); CKeeper J = K; fg_Copies(J); } }; // W ctor two_copies
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:139: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:139: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_two_member : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_two_member() { CKeeper K([this] { mp_M.f_Clear(); }); CKeeper J = K; mp_K = J; } }; // W ctor two_member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:139: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:139: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_two_assigned : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_two_assigned() { CKeeper J; CKeeper K([this] { mp_M.f_Clear(); }); J = K; g_K = J; } }; // W ctor two_assigned
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:154: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:154: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_named : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_named() { auto l = [this] { mp_M.f_Clear(); }; CKeeper K(l); } }; // C ctor named
struct C_named_const : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_named_const() { auto l = [this] { mp_M.f_Clear(); }; CKeeper K(l); fg_TakeConst(K); } }; // C|C known (right: C|W) ctor named_const
struct C_named_copies : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_named_copies() { auto l = [this] { mp_M.f_Clear(); }; CKeeper K(l); fg_Copies(K); } }; // C|C known (right: W|W) ctor named_copies
struct C_named_moved : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_named_moved() { auto l = [this] { mp_M.f_Clear(); }; CKeeper K(fg_Mv(l)); g_K = K; } }; // W ctor named_moved
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:140: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:140: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_named_member : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_named_member() { auto l = [this] { mp_M.f_Clear(); }; CKeeper K(l); mp_K = K; } }; // C|C known (right: W|W) ctor named_member
struct C_set : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_set() { CKeeper K; K.f_Set([this] { mp_M.f_Clear(); }); } }; // W ctor set, known false until 7.2.1g
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:134: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:134: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_set_const : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_set_const() { CKeeper K; K.f_Set([this] { mp_M.f_Clear(); }); fg_TakeConst(K); } }; // W ctor set_const, with the option off known false until 7.2.1g
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:146: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:146: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_set_copies : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_set_copies() { CKeeper K; K.f_Set([this] { mp_M.f_Clear(); }); fg_Copies(K); } }; // W ctor set_copies
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:148: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:148: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_assigned : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_assigned() { CKeeper K; K = [this] { mp_M.f_Clear(); }; } }; // ? ctor assigned
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:140: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:140: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_assigned_copies : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_assigned_copies() { CKeeper K; K = [this] { mp_M.f_Clear(); }; fg_Copies(K); } }; // W ctor assigned_copies
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:154: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:154: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_in_struct : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_in_struct() { CHas S{CKeeper([this] { mp_M.f_Clear(); })}; fg_Copies(S.m_k); } }; // W ctor in_struct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:142: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:142: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_set_struct : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_set_struct() { CHas S; S.m_k.f_Set([this] { mp_M.f_Clear(); }); fg_Copies(S.m_k); } }; // W ctor set_struct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:149: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:149: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_set_struct_local : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_set_struct_local() { CHas S; S.m_k.f_Set([this] { mp_M.f_Clear(); }); } }; // W ctor set_struct_local, known false until 7.2.1g
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:161: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:161: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_nested : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_nested() { CKeeper K([this] { auto l = [this] { mp_M.f_Clear(); }; l(); }); fg_Copies(K); } }; // W ctor nested
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:149: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:149: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_nested_keeper : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_nested_keeper() { CKeeper K([this] { CKeeper J([this] { mp_M.f_Clear(); }); fg_Copies(J); }); } }; // W ctor nested_keeper
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:164: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:164: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_nested_local : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_nested_local() { CKeeper K([this] { CKeeper J([this] { mp_M.f_Clear(); }); }); } }; // C ctor nested_local
struct C_nested_outer : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_nested_outer() { CKeeper K([this] { CKeeper J([this] { mp_M.f_Clear(); }); }); fg_Copies(K); } }; // W ctor nested_outer
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:162: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:162: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_refname : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_refname() { CKeeper K([this] { mp_M.f_Clear(); }); CKeeper const &r = K; fg_Copies(r); } }; // W ctor refname
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:133: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:133: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_ptr : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_ptr() { CKeeper K([this] { mp_M.f_Clear(); }); CKeeper const *p = &K; fg_Copies(*p); } }; // W ctor ptr
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:125: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:125: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_static : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_static() { static CKeeper K([this] { mp_M.f_Clear(); }); } }; // W ctor static
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:138: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:138: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_reference : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_reference() { CKeeper &&K = CKeeper([this] { mp_M.f_Clear(); }); fg_Copies(K); } }; // W ctor reference
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:149: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:149: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_thrown : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_thrown() { CKeeper K([this] { mp_M.f_Clear(); }); throw K; } }; // W ctor thrown
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:131: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:131: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_captured : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_captured() { CKeeper K([this] { mp_M.f_Clear(); }); g_K = CKeeper([K] { (void)K; }); } }; // W ctor captured
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:135: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:135: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_later : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_later() { CKeeper K; fg_Copies(K); K.f_Set([this] { mp_M.f_Clear(); }); } }; // W|W known (right: C|C) ctor later
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:152: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:152: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct C_loop : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; C_loop() { CKeeper K; for (int i = 0; i < 2; ++i) { fg_Copies(K); K.f_Set([this] { mp_M.f_Clear(); }); } } }; // W ctor loop
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:180: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:180: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct D_local : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; ~D_local() { CKeeper K([this] { mp_M.f_Clear(); }); } }; // C dtor local
struct D_const : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; ~D_const() { CKeeper K([this] { mp_M.f_Clear(); }); fg_TakeConst(K); } }; // C|W dtor const
// CHECK-MESSAGES-ON: :[[@LINE-1]]:130: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct D_log : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; ~D_log() { CKeeper K([this] { mp_M.f_Clear(); }); fg_Log(K); } }; // W dtor log
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:126: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:126: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct D_logT : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; ~D_logT() { CKeeper K([this] { mp_M.f_Clear(); }); fg_LogT(K); } }; // W dtor logT
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:128: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:128: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
struct D_copies : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M; CKeeper mp_K; ~D_copies() { CKeeper K([this] { mp_M.f_Clear(); }); fg_Copies(K); } }; // W dtor copies
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:132: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:132: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
