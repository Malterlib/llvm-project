// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The forms of a review of the walk head. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using CMap = TCMap<int, int>; template <typename T> struct TCUniquePointer { T *m_p; TCUniquePointer(); TCUniquePointer(TCUniquePointer &&); T &operator * () const; T *operator -> () const; };
struct CHold { DMibActorEntries(Destroy) CMap m_M; }; struct CRef { DMibActorEntries(Destroy) CMap &m_R; }; struct CPtr { DMibActorEntries(Destroy) CMap *m_P; }; struct CIn { CHold &m_H; CHold *m_pH; CHold m_V; TCUniquePointer<CHold> m_pU; TCSharedPointer<CHold> m_pS; CHold *m_a[2]; CHold m_h[2]; }; struct CDisp9 { template <typename F> void operator / (DMibKeepsArgument F &&_f) const; }; extern bool g_b; extern CDisp9 const &g_Disp9; CHold &fg_Any(); struct CDer : CHold { int i; }; union CU { int i; CHold m_H; CU(); ~CU(); };
struct CA : NMib::NConcurrency::CActor { CHold mp_H; TCUniquePointer<CHold> mp_pU; TCSharedPointer<CHold> mp_pS;
	void f_ref_direct(CHold &_r) { CRef L{mp_H.m_M}; L.m_R.f_Clear(); } // W ref direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:51: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:51: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ref_result(CHold &_r) { CRef L{mp_H.m_M}; auto f = [&]() -> CMap & { return L.m_R; }; f().f_Clear(); } // W ref result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:95: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:95: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ref_param(CHold &_r) { CRef L{mp_H.m_M}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_R); } // W ref param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:74: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:74: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ref_inside(CHold &_r) { CRef L{mp_H.m_M}; auto f = [&] { L.m_R.f_Clear(); }; f(); } // W ref inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ref_leaves(CHold &_r) { CRef L{mp_H.m_M}; g_Disp9 / [&] { L.m_R.f_Clear(); }; } // W ref leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:61: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:67: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptr_direct(CHold &_r) { CPtr L{&mp_H.m_M}; (*L.m_P).f_Clear(); } // W ptr direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptr_result(CHold &_r) { CPtr L{&mp_H.m_M}; auto f = [&]() -> CMap & { return (*L.m_P); }; f().f_Clear(); } // W ptr result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:99: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:99: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptr_param(CHold &_r) { CPtr L{&mp_H.m_M}; auto f = [&](CMap &r) { r.f_Clear(); }; f((*L.m_P)); } // W ptr param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:75: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:75: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptr_inside(CHold &_r) { CPtr L{&mp_H.m_M}; auto f = [&] { (*L.m_P).f_Clear(); }; f(); } // W ptr inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptr_leaves(CHold &_r) { CPtr L{&mp_H.m_M}; g_Disp9 / [&] { (*L.m_P).f_Clear(); }; } // W ptr leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:68: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:62: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:63: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:68: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inref_direct(CHold &_r) { CIn L{mp_H, &mp_H}; L.m_H.m_M.f_Clear(); } // W inref direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:55: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:55: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inref_result(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&]() -> CMap & { return L.m_H.m_M; }; f().f_Clear(); } // W inref result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:103: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:103: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inref_param(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_H.m_M); } // W inref param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:78: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:78: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inref_inside(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&] { L.m_H.m_M.f_Clear(); }; f(); } // W inref inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inref_leaves(CHold &_r) { CIn L{mp_H, &mp_H}; g_Disp9 / [&] { L.m_H.m_M.f_Clear(); }; } // W inref leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:65: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inptr_direct(CHold &_r) { CIn L{mp_H, &mp_H}; L.m_pH->m_M.f_Clear(); } // W inptr direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:55: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:55: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inptr_result(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&]() -> CMap & { return L.m_pH->m_M; }; f().f_Clear(); } // W inptr result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:105: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:105: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inptr_param(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_pH->m_M); } // W inptr param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:78: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:78: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inptr_inside(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&] { L.m_pH->m_M.f_Clear(); }; f(); } // W inptr inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inptr_leaves(CHold &_r) { CIn L{mp_H, &mp_H}; g_Disp9 / [&] { L.m_pH->m_M.f_Clear(); }; } // W inptr leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:65: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inval_direct(CHold &_r) { CIn L{mp_H, &mp_H}; L.m_V.m_M.f_Clear(); } // C inval direct
	void f_inval_result(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&]() -> CMap & { return L.m_V.m_M; }; f().f_Clear(); } // C inval result
	void f_inval_param(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_V.m_M); } // C inval param
	void f_inval_inside(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&] { L.m_V.m_M.f_Clear(); }; f(); } // W|W known (right: C|C) inval inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inval_leaves(CHold &_r) { CIn L{mp_H, &mp_H}; g_Disp9 / [&] { L.m_V.m_M.f_Clear(); }; } // ? inval leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:65: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inunique_direct(CHold &_r) { CIn L{mp_H, &mp_H}; L.m_pU->m_M.f_Clear(); } // C inunique direct
	void f_inunique_result(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&]() -> CMap & { return L.m_pU->m_M; }; f().f_Clear(); } // W|W known (right: C|C) inunique result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:108: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:108: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inunique_param(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_pU->m_M); } // W|W known (right: C|C) inunique param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:81: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:81: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inunique_inside(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&] { L.m_pU->m_M.f_Clear(); }; f(); } // W|W known (right: C|C) inunique inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:73: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:73: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inunique_leaves(CHold &_r) { CIn L{mp_H, &mp_H}; g_Disp9 / [&] { L.m_pU->m_M.f_Clear(); }; } // ? inunique leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:74: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:69: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:74: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inshared_direct(CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, mp_pS}; L.m_pS->m_M.f_Clear(); } // C|C known (right: W|W) inshared direct
	void f_inshared_result(CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, mp_pS}; auto f = [&]() -> CMap & { return L.m_pS->m_M; }; f().f_Clear(); } // W inshared result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:123: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:123: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inshared_param(CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, mp_pS}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_pS->m_M); } // W inshared param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:96: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:96: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inshared_inside(CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, mp_pS}; auto f = [&] { L.m_pS->m_M.f_Clear(); }; f(); } // W inshared inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:88: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:88: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inshared_leaves(CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, mp_pS}; g_Disp9 / [&] { L.m_pS->m_M.f_Clear(); }; } // W inshared leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:89: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:83: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:84: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:89: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inarrayptr_direct(CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, {}, {&mp_H, &mp_H}}; L.m_a[1]->m_M.f_Clear(); } // W inarrayptr direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:88: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:88: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inarrayptr_result(CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, {}, {&mp_H, &mp_H}}; auto f = [&]() -> CMap & { return L.m_a[1]->m_M; }; f().f_Clear(); } // W inarrayptr result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:140: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:140: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inarrayptr_param(CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, {}, {&mp_H, &mp_H}}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_a[1]->m_M); } // W inarrayptr param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:111: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:111: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inarrayptr_inside(CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, {}, {&mp_H, &mp_H}}; auto f = [&] { L.m_a[1]->m_M.f_Clear(); }; f(); } // W inarrayptr inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:103: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:103: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inarrayptr_leaves(CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, {}, {&mp_H, &mp_H}}; g_Disp9 / [&] { L.m_a[1]->m_M.f_Clear(); }; } // W inarrayptr leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:104: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:98: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:99: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:104: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inarray_direct(CHold &_r) { CIn L{mp_H, &mp_H}; L.m_h[1].m_M.f_Clear(); } // C inarray direct
	void f_inarray_result(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&]() -> CMap & { return L.m_h[1].m_M; }; f().f_Clear(); } // C inarray result
	void f_inarray_param(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_h[1].m_M); } // C inarray param
	void f_inarray_inside(CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&] { L.m_h[1].m_M.f_Clear(); }; f(); } // W|W known (right: C|C) inarray inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:72: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:72: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_inarray_leaves(CHold &_r) { CIn L{mp_H, &mp_H}; g_Disp9 / [&] { L.m_h[1].m_M.f_Clear(); }; } // ? inarray leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:73: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:73: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_copythis_direct(CHold &_r) { CHold L = mp_H; L.m_M.f_Clear(); } // C copythis direct
	void f_copythis_result(CHold &_r) { CHold L = mp_H; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // C copythis result
	void f_copythis_param(CHold &_r) { CHold L = mp_H; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // C copythis param
	void f_copythis_inside(CHold &_r) { CHold L = mp_H; auto f = [&] { L.m_M.f_Clear(); }; f(); } // C|W known (right: C|C) copythis inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	void f_copythis_leaves(CHold &_r) { CHold L = mp_H; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // ? copythis leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:64: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:65: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_binding_ref_direct(CHold &_r) { auto &[a] = mp_H; a.f_Clear(); } // W binding_ref direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:59: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:59: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_binding_ref_result(CHold &_r) { auto &[a] = mp_H; auto f = [&]() -> CMap & { return a; }; f().f_Clear(); } // W binding_ref result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:99: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:99: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	void f_binding_ref_param(CHold &_r) { auto &[a] = mp_H; auto f = [&](CMap &r) { r.f_Clear(); }; f(a); } // W binding_ref param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:82: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:82: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	void f_binding_ref_inside(CHold &_r) { auto &[a] = mp_H; auto f = [&] { a.f_Clear(); }; f(); } // W binding_ref inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:74: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:74: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	void f_binding_ref_leaves(CHold &_r) { auto &[a] = mp_H; g_Disp9 / [&] { a.f_Clear(); }; } // W binding_ref leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure{{.*}}
	void f_binding_copy_direct(CHold &_r) { auto [a] = mp_H; a.f_Clear(); } // C binding_copy direct
	void f_binding_copy_result(CHold &_r) { auto [a] = mp_H; auto f = [&]() -> CMap & { return a; }; f().f_Clear(); } // C|W known (right: C|C) binding_copy result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
	void f_binding_copy_param(CHold &_r) { auto [a] = mp_H; auto f = [&](CMap &r) { r.f_Clear(); }; f(a); } // C|W known (right: C|C) binding_copy param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:100: warning: 'm_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator()', whose parameter '{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:100: warning: 'm_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator()', whose parameter '{{.*}}
	void f_binding_copy_inside(CHold &_r) { auto [a] = mp_H; auto f = [&] { a.f_Clear(); }; f(); } // C|W known (right: C|C) binding_copy inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
	void f_binding_copy_leaves(CHold &_r) { auto [a] = mp_H; g_Disp9 / [&] { a.f_Clear(); }; } // ? binding_copy leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: '[a]' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:70: warning: '[a]' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure{{.*}}
	void f_refmember_direct(CHold &_r) { CHold &L = mp_H; L.m_M.f_Clear(); } // W refmember direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:56: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:56: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_refmember_result(CHold &_r) { CHold &L = mp_H; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W refmember result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:100: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:100: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_refmember_param(CHold &_r) { CHold &L = mp_H; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W refmember param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:79: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:79: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_refmember_inside(CHold &_r) { CHold &L = mp_H; auto f = [&] { L.m_M.f_Clear(); }; f(); } // W refmember inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_refmember_leaves(CHold &_r) { CHold &L = mp_H; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W refmember leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:72: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:72: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_refany_direct(CHold &_r) { CHold &L = fg_Any(); L.m_M.f_Clear(); } // W refany direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:57: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:57: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_refany_result(CHold &_r) { CHold &L = fg_Any(); auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W refany result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:101: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:101: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_refany_param(CHold &_r) { CHold &L = fg_Any(); auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W refany param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:80: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:80: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_refany_inside(CHold &_r) { CHold &L = fg_Any(); auto f = [&] { L.m_M.f_Clear(); }; f(); } // W refany inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:72: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:72: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_refany_leaves(CHold &_r) { CHold &L = fg_Any(); g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W refany leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:73: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:73: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptrlocal_direct(CHold &_r) { CHold L; CHold *p = &L; p->m_M.f_Clear(); } // C ptrlocal direct
	void f_ptrlocal_result(CHold &_r) { CHold L; CHold *p = &L; auto f = [&]() -> CMap & { return p->m_M; }; f().f_Clear(); } // C ptrlocal result
	void f_ptrlocal_param(CHold &_r) { CHold L; CHold *p = &L; auto f = [&](CMap &r) { r.f_Clear(); }; f(p->m_M); } // C ptrlocal param
	void f_ptrlocal_inside(CHold &_r) { CHold L; CHold *p = &L; auto f = [&] { p->m_M.f_Clear(); }; f(); } // C|W known (right: C|C) ptrlocal inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:77: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:77: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	void f_ptrlocal_leaves(CHold &_r) { CHold L; CHold *p = &L; g_Disp9 / [&] { p->m_M.f_Clear(); }; } // ? ptrlocal leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:78: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:72: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:73: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:78: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptrre_direct(CHold &_r) { CHold L; CHold *p = &L; p = &mp_H; p->m_M.f_Clear(); } // W ptrre direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptrre_result(CHold &_r) { CHold L; CHold *p = &L; p = &mp_H; auto f = [&]() -> CMap & { return p->m_M; }; f().f_Clear(); } // W ptrre result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:115: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:115: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptrre_param(CHold &_r) { CHold L; CHold *p = &L; p = &mp_H; auto f = [&](CMap &r) { r.f_Clear(); }; f(p->m_M); } // W ptrre param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:93: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:93: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptrre_inside(CHold &_r) { CHold L; CHold *p = &L; p = &mp_H; auto f = [&] { p->m_M.f_Clear(); }; f(); } // W ptrre inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:85: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:85: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptrre_leaves(CHold &_r) { CHold L; CHold *p = &L; p = &mp_H; g_Disp9 / [&] { p->m_M.f_Clear(); }; } // W ptrre leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:86: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:80: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:81: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:86: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptrcond_direct(CHold &_r) { CHold L; CHold *p = g_b ? &L : &mp_H; p->m_M.f_Clear(); } // W ptrcond direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:75: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:75: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptrcond_result(CHold &_r) { CHold L; CHold *p = g_b ? &L : &mp_H; auto f = [&]() -> CMap & { return p->m_M; }; f().f_Clear(); } // W ptrcond result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:120: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:120: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptrcond_param(CHold &_r) { CHold L; CHold *p = g_b ? &L : &mp_H; auto f = [&](CMap &r) { r.f_Clear(); }; f(p->m_M); } // W ptrcond param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:98: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:98: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptrcond_inside(CHold &_r) { CHold L; CHold *p = g_b ? &L : &mp_H; auto f = [&] { p->m_M.f_Clear(); }; f(); } // W ptrcond inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:90: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:90: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_ptrcond_leaves(CHold &_r) { CHold L; CHold *p = g_b ? &L : &mp_H; g_Disp9 / [&] { p->m_M.f_Clear(); }; } // W ptrcond leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:91: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:85: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:86: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:91: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_static_direct(CHold &_r) { static CHold L; L.m_M.f_Clear(); } // W static direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_static_result(CHold &_r) { static CHold L; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W static result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:96: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:96: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_static_param(CHold &_r) { static CHold L; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W static param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:75: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:75: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_static_inside(CHold &_r) { static CHold L; auto f = [&] { L.m_M.f_Clear(); }; f(); } // W static inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_static_leaves(CHold &_r) { static CHold L; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W static leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:68: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_threadlocal_direct(CHold &_r) { thread_local CHold L; L.m_M.f_Clear(); } // W threadlocal direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:63: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:63: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_threadlocal_result(CHold &_r) { thread_local CHold L; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W threadlocal result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:107: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:107: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_threadlocal_param(CHold &_r) { thread_local CHold L; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W threadlocal param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:86: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:86: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_threadlocal_inside(CHold &_r) { thread_local CHold L; auto f = [&] { L.m_M.f_Clear(); }; f(); } // W threadlocal inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:78: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:78: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_threadlocal_leaves(CHold &_r) { thread_local CHold L; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W threadlocal leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:79: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:79: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_unique_direct(CHold &_r) { auto &L = *mp_pU; L.m_M.f_Clear(); } // W unique direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:54: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:54: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_unique_result(CHold &_r) { auto &L = *mp_pU; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W unique result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:98: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:98: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_unique_param(CHold &_r) { auto &L = *mp_pU; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W unique param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:77: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:77: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_unique_inside(CHold &_r) { auto &L = *mp_pU; auto f = [&] { L.m_M.f_Clear(); }; f(); } // W unique inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_unique_leaves(CHold &_r) { auto &L = *mp_pU; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W unique leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_sharedref_direct(CHold &_r) { auto &L = *mp_pS; L.m_M.f_Clear(); } // W sharedref direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:57: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:57: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_sharedref_result(CHold &_r) { auto &L = *mp_pS; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W sharedref result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:101: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:101: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_sharedref_param(CHold &_r) { auto &L = *mp_pS; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W sharedref param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:80: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:80: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_sharedref_inside(CHold &_r) { auto &L = *mp_pS; auto f = [&] { L.m_M.f_Clear(); }; f(); } // W sharedref inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:72: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:72: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_sharedref_leaves(CHold &_r) { auto &L = *mp_pS; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W sharedref leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:73: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:73: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_param_direct(CHold &_r) { CHold &L = _r; L.m_M.f_Clear(); } // W param direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:50: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:50: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_param_result(CHold &_r) { CHold &L = _r; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W param result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:94: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:94: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_param_param(CHold &_r) { CHold &L = _r; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W param param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:73: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:73: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_param_inside(CHold &_r) { CHold &L = _r; auto f = [&] { L.m_M.f_Clear(); }; f(); } // W param inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:65: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:65: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_param_leaves(CHold &_r) { CHold &L = _r; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W param leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_der_direct(CHold &_r) { CDer L; L.m_M.f_Clear(); } // C der direct
	void f_der_result(CHold &_r) { CDer L; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // C der result
	void f_der_param(CHold &_r) { CDer L; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // C der param
	void f_der_inside(CHold &_r) { CDer L; auto f = [&] { L.m_M.f_Clear(); }; f(); } // C|W known (right: C|C) der inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:56: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:56: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	void f_der_leaves(CHold &_r) { CDer L; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // ? der leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:57: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:57: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_union_direct(CHold &_r) { CU L; L.m_H.m_M.f_Clear(); } // C union direct
	void f_union_result(CHold &_r) { CU L; auto f = [&]() -> CMap & { return L.m_H.m_M; }; f().f_Clear(); } // C union result
	void f_union_param(CHold &_r) { CU L; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_H.m_M); } // C union param
	void f_union_inside(CHold &_r) { CU L; auto f = [&] { L.m_H.m_M.f_Clear(); }; f(); } // C|W known (right: C|C) union inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:56: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:56: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	void f_union_leaves(CHold &_r) { CU L; g_Disp9 / [&] { L.m_H.m_M.f_Clear(); }; } // ? union leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:57: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:57: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_rvref_direct(CHold &_r) { CHold &&L = static_cast<CHold &&>(mp_H); L.m_M.f_Clear(); } // W rvref direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:76: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:76: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_rvref_result(CHold &_r) { CHold &&L = static_cast<CHold &&>(mp_H); auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W rvref result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:120: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:120: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_rvref_param(CHold &_r) { CHold &&L = static_cast<CHold &&>(mp_H); auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W rvref param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:99: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:99: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_rvref_inside(CHold &_r) { CHold &&L = static_cast<CHold &&>(mp_H); auto f = [&] { L.m_M.f_Clear(); }; f(); } // W rvref inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:91: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:91: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_rvref_leaves(CHold &_r) { CHold &&L = static_cast<CHold &&>(mp_H); g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W rvref leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:92: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:92: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_casted_direct(CHold &_r) { CHold &L = *reinterpret_cast<CHold *>(&mp_H); L.m_M.f_Clear(); } // W casted direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:82: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:82: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_casted_result(CHold &_r) { CHold &L = *reinterpret_cast<CHold *>(&mp_H); auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W casted result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:126: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:126: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_casted_param(CHold &_r) { CHold &L = *reinterpret_cast<CHold *>(&mp_H); auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W casted param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:105: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:105: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_casted_inside(CHold &_r) { CHold &L = *reinterpret_cast<CHold *>(&mp_H); auto f = [&] { L.m_M.f_Clear(); }; f(); } // W casted inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:97: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:97: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_casted_leaves(CHold &_r) { CHold &L = *reinterpret_cast<CHold *>(&mp_H); g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W casted leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:98: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:98: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_swapref_direct(CHold &_r) { CHold V; CHold &L = V; L.m_M.f_Clear(); } // C swapref direct
	void f_swapref_result(CHold &_r) { CHold V; CHold &L = V; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // C swapref result
	void f_swapref_param(CHold &_r) { CHold V; CHold &L = V; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // C swapref param
	void f_swapref_inside(CHold &_r) { CHold V; CHold &L = V; auto f = [&] { L.m_M.f_Clear(); }; f(); } // C|W known (right: C|C) swapref inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:75: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:75: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	void f_swapref_leaves(CHold &_r) { CHold V; CHold &L = V; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // ? swapref leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:76: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'V' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:71: warning: 'V' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:76: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_extended_direct(CHold &_r) { CHold const &V = mp_H; CHold &L = const_cast<CHold &>(V); L.m_M.f_Clear(); } // W extended direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:96: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:96: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_extended_result(CHold &_r) { CHold const &V = mp_H; CHold &L = const_cast<CHold &>(V); auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W extended result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:140: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:140: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_extended_param(CHold &_r) { CHold const &V = mp_H; CHold &L = const_cast<CHold &>(V); auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W extended param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:119: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:119: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_extended_inside(CHold &_r) { CHold const &V = mp_H; CHold &L = const_cast<CHold &>(V); auto f = [&] { L.m_M.f_Clear(); }; f(); } // W extended inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:111: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:111: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	void f_extended_leaves(CHold &_r) { CHold const &V = mp_H; CHold &L = const_cast<CHold &>(V); g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W extended leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:112: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:112: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
};
struct CB : NMib::NConcurrency::CActor { CHold mp_H; TCUniquePointer<CHold> mp_pU; TCSharedPointer<CHold> mp_pS;
	CB(int (&)[2], CHold &_r) { CRef L{mp_H.m_M}; L.m_R.f_Clear(); } // ? ref direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:48: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[3], CHold &_r) { CRef L{mp_H.m_M}; auto f = [&]() -> CMap & { return L.m_R; }; f().f_Clear(); } // ? ref result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:92: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:92: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[4], CHold &_r) { CRef L{mp_H.m_M}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_R); } // ? ref param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:72: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:72: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[5], CHold &_r) { CRef L{mp_H.m_M}; auto f = [&] { L.m_R.f_Clear(); }; f(); } // ? ref inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:63: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:63: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[6], CHold &_r) { CRef L{mp_H.m_M}; g_Disp9 / [&] { L.m_R.f_Clear(); }; } // ? ref leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:64: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:58: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:64: warning: 'm_R' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[7], CHold &_r) { CPtr L{&mp_H.m_M}; (*L.m_P).f_Clear(); } // ? ptr direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:49: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:49: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[8], CHold &_r) { CPtr L{&mp_H.m_M}; auto f = [&]() -> CMap & { return (*L.m_P); }; f().f_Clear(); } // ? ptr result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:96: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:96: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[9], CHold &_r) { CPtr L{&mp_H.m_M}; auto f = [&](CMap &r) { r.f_Clear(); }; f((*L.m_P)); } // ? ptr param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:73: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:73: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[10], CHold &_r) { CPtr L{&mp_H.m_M}; auto f = [&] { (*L.m_P).f_Clear(); }; f(); } // ? ptr inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:65: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:65: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[11], CHold &_r) { CPtr L{&mp_H.m_M}; g_Disp9 / [&] { (*L.m_P).f_Clear(); }; } // ? ptr leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:60: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:66: warning: 'm_P' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[12], CHold &_r) { CIn L{mp_H, &mp_H}; L.m_H.m_M.f_Clear(); } // ? inref direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:51: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:51: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[13], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&]() -> CMap & { return L.m_H.m_M; }; f().f_Clear(); } // ? inref result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:99: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:99: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[14], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_H.m_M); } // ? inref param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:75: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:75: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[15], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&] { L.m_H.m_M.f_Clear(); }; f(); } // ? inref inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[16], CHold &_r) { CIn L{mp_H, &mp_H}; g_Disp9 / [&] { L.m_H.m_M.f_Clear(); }; } // ? inref leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:61: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[17], CHold &_r) { CIn L{mp_H, &mp_H}; L.m_pH->m_M.f_Clear(); } // ? inptr direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:51: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:51: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[18], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&]() -> CMap & { return L.m_pH->m_M; }; f().f_Clear(); } // ? inptr result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:101: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:101: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[19], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_pH->m_M); } // ? inptr param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:75: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:75: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[20], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&] { L.m_pH->m_M.f_Clear(); }; f(); } // ? inptr inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[21], CHold &_r) { CIn L{mp_H, &mp_H}; g_Disp9 / [&] { L.m_pH->m_M.f_Clear(); }; } // ? inptr leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:61: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[22], CHold &_r) { CIn L{mp_H, &mp_H}; L.m_V.m_M.f_Clear(); } // C inval direct
	CB(int (&)[23], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&]() -> CMap & { return L.m_V.m_M; }; f().f_Clear(); } // C inval result
	CB(int (&)[24], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_V.m_M); } // C inval param
	CB(int (&)[25], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&] { L.m_V.m_M.f_Clear(); }; f(); } // W|W known (right: C|C) inval inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[26], CHold &_r) { CIn L{mp_H, &mp_H}; g_Disp9 / [&] { L.m_V.m_M.f_Clear(); }; } // ? inval leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:61: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[27], CHold &_r) { CIn L{mp_H, &mp_H}; L.m_pU->m_M.f_Clear(); } // C inunique direct
	CB(int (&)[28], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&]() -> CMap & { return L.m_pU->m_M; }; f().f_Clear(); } // W|W known (right: C|C) inunique result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:101: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:101: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[29], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_pU->m_M); } // W|W known (right: C|C) inunique param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:75: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:75: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[30], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&] { L.m_pU->m_M.f_Clear(); }; f(); } // W|W known (right: C|C) inunique inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[31], CHold &_r) { CIn L{mp_H, &mp_H}; g_Disp9 / [&] { L.m_pU->m_M.f_Clear(); }; } // ? inunique leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:61: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[32], CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, mp_pS}; L.m_pS->m_M.f_Clear(); } // C|C known (right: W|W) inshared direct
	CB(int (&)[33], CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, mp_pS}; auto f = [&]() -> CMap & { return L.m_pS->m_M; }; f().f_Clear(); } // W inshared result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:116: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:116: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[34], CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, mp_pS}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_pS->m_M); } // W inshared param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:90: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:90: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[35], CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, mp_pS}; auto f = [&] { L.m_pS->m_M.f_Clear(); }; f(); } // W inshared inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:81: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:81: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[36], CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, mp_pS}; g_Disp9 / [&] { L.m_pS->m_M.f_Clear(); }; } // W inshared leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:82: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:76: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:77: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:82: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[37], CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, {}, {&mp_H, &mp_H}}; L.m_a[1]->m_M.f_Clear(); } // W inarrayptr direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:79: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:79: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[38], CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, {}, {&mp_H, &mp_H}}; auto f = [&]() -> CMap & { return L.m_a[1]->m_M; }; f().f_Clear(); } // W inarrayptr result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:131: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:131: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[39], CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, {}, {&mp_H, &mp_H}}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_a[1]->m_M); } // W inarrayptr param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:103: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:103: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[40], CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, {}, {&mp_H, &mp_H}}; auto f = [&] { L.m_a[1]->m_M.f_Clear(); }; f(); } // W inarrayptr inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:94: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:94: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[41], CHold &_r) { CIn L{mp_H, &mp_H, {}, {}, {}, {&mp_H, &mp_H}}; g_Disp9 / [&] { L.m_a[1]->m_M.f_Clear(); }; } // W inarrayptr leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:95: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:89: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:90: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:95: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[42], CHold &_r) { CIn L{mp_H, &mp_H}; L.m_h[1].m_M.f_Clear(); } // C inarray direct
	CB(int (&)[43], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&]() -> CMap & { return L.m_h[1].m_M; }; f().f_Clear(); } // C inarray result
	CB(int (&)[44], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_h[1].m_M); } // C inarray param
	CB(int (&)[45], CHold &_r) { CIn L{mp_H, &mp_H}; auto f = [&] { L.m_h[1].m_M.f_Clear(); }; f(); } // W|W known (right: C|C) inarray inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[46], CHold &_r) { CIn L{mp_H, &mp_H}; g_Disp9 / [&] { L.m_h[1].m_M.f_Clear(); }; } // ? inarray leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:61: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[47], CHold &_r) { CHold L = mp_H; L.m_M.f_Clear(); } // C copythis direct
	CB(int (&)[48], CHold &_r) { CHold L = mp_H; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // C copythis result
	CB(int (&)[49], CHold &_r) { CHold L = mp_H; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // C copythis param
	CB(int (&)[50], CHold &_r) { CHold L = mp_H; auto f = [&] { L.m_M.f_Clear(); }; f(); } // C|W known (right: C|C) copythis inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:62: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:62: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[51], CHold &_r) { CHold L = mp_H; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // ? copythis leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:63: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:57: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:63: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[52], CHold &_r) { auto &[a] = mp_H; a.f_Clear(); } // C binding_ref direct
	CB(int (&)[53], CHold &_r) { auto &[a] = mp_H; auto f = [&]() -> CMap & { return a; }; f().f_Clear(); } // C|W known (right: C|C) binding_ref result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:59: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:59: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
	CB(int (&)[54], CHold &_r) { auto &[a] = mp_H; auto f = [&](CMap &r) { r.f_Clear(); }; f(a); } // C|W known (right: C|C) binding_ref param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:91: warning: 'm_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator()', whose parameter '{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:91: warning: 'm_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator()', whose parameter '{{.*}}
	CB(int (&)[55], CHold &_r) { auto &[a] = mp_H; auto f = [&] { a.f_Clear(); }; f(); } // C|W known (right: C|C) binding_ref inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:59: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:59: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
	CB(int (&)[56], CHold &_r) { auto &[a] = mp_H; g_Disp9 / [&] { a.f_Clear(); }; } // ? binding_ref leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:60: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:60: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure{{.*}}
	CB(int (&)[57], CHold &_r) { auto [a] = mp_H; a.f_Clear(); } // C binding_copy direct
	CB(int (&)[58], CHold &_r) { auto [a] = mp_H; auto f = [&]() -> CMap & { return a; }; f().f_Clear(); } // C|W known (right: C|C) binding_copy result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:58: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:58: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
	CB(int (&)[59], CHold &_r) { auto [a] = mp_H; auto f = [&](CMap &r) { r.f_Clear(); }; f(a); } // C|W known (right: C|C) binding_copy param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:90: warning: 'm_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator()', whose parameter '{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:90: warning: 'm_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator()', whose parameter '{{.*}}
	CB(int (&)[60], CHold &_r) { auto [a] = mp_H; auto f = [&] { a.f_Clear(); }; f(); } // C|W known (right: C|C) binding_copy inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:58: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:58: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare t{{.*}}
	CB(int (&)[61], CHold &_r) { auto [a] = mp_H; g_Disp9 / [&] { a.f_Clear(); }; } // ? binding_copy leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:59: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:58: warning: '[a]' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:59: warning: '[a]' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:59: warning: 'm_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure{{.*}}
	CB(int (&)[62], CHold &_r) { CHold &L = mp_H; L.m_M.f_Clear(); } // C refmember direct
	CB(int (&)[63], CHold &_r) { CHold &L = mp_H; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // C refmember result
	CB(int (&)[64], CHold &_r) { CHold &L = mp_H; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // C refmember param
	CB(int (&)[65], CHold &_r) { CHold &L = mp_H; auto f = [&] { L.m_M.f_Clear(); }; f(); } // C refmember inside
	CB(int (&)[66], CHold &_r) { CHold &L = mp_H; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // ? refmember leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:64: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:64: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[67], CHold &_r) { CHold &L = fg_Any(); L.m_M.f_Clear(); } // W refany direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[68], CHold &_r) { CHold &L = fg_Any(); auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W refany result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:96: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:96: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[69], CHold &_r) { CHold &L = fg_Any(); auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W refany param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:76: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:76: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[70], CHold &_r) { CHold &L = fg_Any(); auto f = [&] { L.m_M.f_Clear(); }; f(); } // W refany inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:67: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[71], CHold &_r) { CHold &L = fg_Any(); g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W refany leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:68: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[72], CHold &_r) { CHold L; CHold *p = &L; p->m_M.f_Clear(); } // C ptrlocal direct
	CB(int (&)[73], CHold &_r) { CHold L; CHold *p = &L; auto f = [&]() -> CMap & { return p->m_M; }; f().f_Clear(); } // C ptrlocal result
	CB(int (&)[74], CHold &_r) { CHold L; CHold *p = &L; auto f = [&](CMap &r) { r.f_Clear(); }; f(p->m_M); } // C ptrlocal param
	CB(int (&)[75], CHold &_r) { CHold L; CHold *p = &L; auto f = [&] { p->m_M.f_Clear(); }; f(); } // C|W known (right: C|C) ptrlocal inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[76], CHold &_r) { CHold L; CHold *p = &L; g_Disp9 / [&] { p->m_M.f_Clear(); }; } // ? ptrlocal leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:65: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:66: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[77], CHold &_r) { CHold L; CHold *p = &L; p = &mp_H; p->m_M.f_Clear(); } // ? ptrre direct
	CB(int (&)[78], CHold &_r) { CHold L; CHold *p = &L; p = &mp_H; auto f = [&]() -> CMap & { return p->m_M; }; f().f_Clear(); } // ? ptrre result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:111: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:111: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[79], CHold &_r) { CHold L; CHold *p = &L; p = &mp_H; auto f = [&](CMap &r) { r.f_Clear(); }; f(p->m_M); } // ? ptrre param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:90: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:90: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[80], CHold &_r) { CHold L; CHold *p = &L; p = &mp_H; auto f = [&] { p->m_M.f_Clear(); }; f(); } // ? ptrre inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:81: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:81: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[81], CHold &_r) { CHold L; CHold *p = &L; p = &mp_H; g_Disp9 / [&] { p->m_M.f_Clear(); }; } // ? ptrre leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:82: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:76: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:77: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:82: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[82], CHold &_r) { CHold L; CHold *p = g_b ? &L : &mp_H; p->m_M.f_Clear(); } // ? ptrcond direct
	CB(int (&)[83], CHold &_r) { CHold L; CHold *p = g_b ? &L : &mp_H; auto f = [&]() -> CMap & { return p->m_M; }; f().f_Clear(); } // ? ptrcond result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:114: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:114: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[84], CHold &_r) { CHold L; CHold *p = g_b ? &L : &mp_H; auto f = [&](CMap &r) { r.f_Clear(); }; f(p->m_M); } // ? ptrcond param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:93: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:93: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[85], CHold &_r) { CHold L; CHold *p = g_b ? &L : &mp_H; auto f = [&] { p->m_M.f_Clear(); }; f(); } // ? ptrcond inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:84: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[86], CHold &_r) { CHold L; CHold *p = g_b ? &L : &mp_H; g_Disp9 / [&] { p->m_M.f_Clear(); }; } // ? ptrcond leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:85: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:79: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:80: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:85: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[87], CHold &_r) { static CHold L; L.m_M.f_Clear(); } // W static direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:47: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:47: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[88], CHold &_r) { static CHold L; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W static result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:91: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:91: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[89], CHold &_r) { static CHold L; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W static param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[90], CHold &_r) { static CHold L; auto f = [&] { L.m_M.f_Clear(); }; f(); } // W static inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:62: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:62: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[91], CHold &_r) { static CHold L; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W static leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:63: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:63: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[92], CHold &_r) { thread_local CHold L; L.m_M.f_Clear(); } // W threadlocal direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:53: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:53: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[93], CHold &_r) { thread_local CHold L; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W threadlocal result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:97: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:97: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[94], CHold &_r) { thread_local CHold L; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W threadlocal param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:77: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:77: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[95], CHold &_r) { thread_local CHold L; auto f = [&] { L.m_M.f_Clear(); }; f(); } // W threadlocal inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:68: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[96], CHold &_r) { thread_local CHold L; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W threadlocal leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[97], CHold &_r) { auto &L = *mp_pU; L.m_M.f_Clear(); } // C unique direct
	CB(int (&)[98], CHold &_r) { auto &L = *mp_pU; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // C unique result
	CB(int (&)[99], CHold &_r) { auto &L = *mp_pU; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // C unique param
	CB(int (&)[100], CHold &_r) { auto &L = *mp_pU; auto f = [&] { L.m_M.f_Clear(); }; f(); } // C unique inside
	CB(int (&)[101], CHold &_r) { auto &L = *mp_pU; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // ? unique leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[102], CHold &_r) { auto &L = *mp_pS; L.m_M.f_Clear(); } // C|C known (right: W|W) sharedref direct
	CB(int (&)[103], CHold &_r) { auto &L = *mp_pS; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W sharedref result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:94: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:94: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[104], CHold &_r) { auto &L = *mp_pS; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W sharedref param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:74: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:74: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[105], CHold &_r) { auto &L = *mp_pS; auto f = [&] { L.m_M.f_Clear(); }; f(); } // C|C known (right: W|W) sharedref inside
	CB(int (&)[106], CHold &_r) { auto &L = *mp_pS; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W sharedref leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[107], CHold &_r) { CHold &L = _r; L.m_M.f_Clear(); } // W param direct
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:47: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:47: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[108], CHold &_r) { CHold &L = _r; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // W param result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:91: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:91: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[109], CHold &_r) { CHold &L = _r; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // W param param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[110], CHold &_r) { CHold &L = _r; auto f = [&] { L.m_M.f_Clear(); }; f(); } // W param inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:62: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:62: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[111], CHold &_r) { CHold &L = _r; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W param leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:63: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:63: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[112], CHold &_r) { CDer L; L.m_M.f_Clear(); } // C der direct
	CB(int (&)[113], CHold &_r) { CDer L; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // C der result
	CB(int (&)[114], CHold &_r) { CDer L; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // C der param
	CB(int (&)[115], CHold &_r) { CDer L; auto f = [&] { L.m_M.f_Clear(); }; f(); } // C|W known (right: C|C) der inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:55: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:55: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[116], CHold &_r) { CDer L; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // ? der leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:56: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:56: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[117], CHold &_r) { CU L; L.m_H.m_M.f_Clear(); } // C union direct
	CB(int (&)[118], CHold &_r) { CU L; auto f = [&]() -> CMap & { return L.m_H.m_M; }; f().f_Clear(); } // C union result
	CB(int (&)[119], CHold &_r) { CU L; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_H.m_M); } // C union param
	CB(int (&)[120], CHold &_r) { CU L; auto f = [&] { L.m_H.m_M.f_Clear(); }; f(); } // C|W known (right: C|C) union inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:53: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:53: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[121], CHold &_r) { CU L; g_Disp9 / [&] { L.m_H.m_M.f_Clear(); }; } // ? union leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:54: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:48: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:54: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[122], CHold &_r) { CHold &&L = static_cast<CHold &&>(mp_H); L.m_M.f_Clear(); } // C rvref direct
	CB(int (&)[123], CHold &_r) { CHold &&L = static_cast<CHold &&>(mp_H); auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // C|W known (right: C|C) rvref result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:117: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:117: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[124], CHold &_r) { CHold &&L = static_cast<CHold &&>(mp_H); auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // C|W known (right: C|C) rvref param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:97: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:97: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[125], CHold &_r) { CHold &&L = static_cast<CHold &&>(mp_H); auto f = [&] { L.m_M.f_Clear(); }; f(); } // C|W known (right: C|C) rvref inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:88: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:88: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[126], CHold &_r) { CHold &&L = static_cast<CHold &&>(mp_H); g_Disp9 / [&] { L.m_M.f_Clear(); }; } // W rvref leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:89: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:89: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[127], CHold &_r) { CHold &L = *reinterpret_cast<CHold *>(&mp_H); L.m_M.f_Clear(); } // ? casted direct
	CB(int (&)[128], CHold &_r) { CHold &L = *reinterpret_cast<CHold *>(&mp_H); auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // ? casted result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:122: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:122: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[129], CHold &_r) { CHold &L = *reinterpret_cast<CHold *>(&mp_H); auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // ? casted param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:102: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:102: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[130], CHold &_r) { CHold &L = *reinterpret_cast<CHold *>(&mp_H); auto f = [&] { L.m_M.f_Clear(); }; f(); } // ? casted inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:93: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:93: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[131], CHold &_r) { CHold &L = *reinterpret_cast<CHold *>(&mp_H); g_Disp9 / [&] { L.m_M.f_Clear(); }; } // ? casted leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:94: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:94: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[132], CHold &_r) { CHold V; CHold &L = V; L.m_M.f_Clear(); } // C swapref direct
	CB(int (&)[133], CHold &_r) { CHold V; CHold &L = V; auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // C swapref result
	CB(int (&)[134], CHold &_r) { CHold V; CHold &L = V; auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // C swapref param
	CB(int (&)[135], CHold &_r) { CHold V; CHold &L = V; auto f = [&] { L.m_M.f_Clear(); }; f(); } // C|W known (right: C|C) swapref inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[136], CHold &_r) { CHold V; CHold &L = V; g_Disp9 / [&] { L.m_M.f_Clear(); }; } // ? swapref leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:65: warning: 'V' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:66: warning: 'V' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:71: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
	CB(int (&)[137], CHold &_r) { CHold const &V = mp_H; CHold &L = const_cast<CHold &>(V); L.m_M.f_Clear(); } // ? extended direct
	CB(int (&)[138], CHold &_r) { CHold const &V = mp_H; CHold &L = const_cast<CHold &>(V); auto f = [&]() -> CMap & { return L.m_M; }; f().f_Clear(); } // ? extended result
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:134: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:134: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[139], CHold &_r) { CHold const &V = mp_H; CHold &L = const_cast<CHold &>(V); auto f = [&](CMap &r) { r.f_Clear(); }; f(L.m_M); } // ? extended param
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:114: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:114: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[140], CHold &_r) { CHold const &V = mp_H; CHold &L = const_cast<CHold &>(V); auto f = [&] { L.m_M.f_Clear(); }; f(); } // ? extended inside
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:105: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:105: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on {{.*}}
	CB(int (&)[141], CHold &_r) { CHold const &V = mp_H; CHold &L = const_cast<CHold &>(V); g_Disp9 / [&] { L.m_M.f_Clear(); }; } // ? extended leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:106: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:106: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the{{.*}}
};
