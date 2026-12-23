// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// A closure puts pointers to entries into a later local container: what else is done with that. A key that is a pointer, a member beside it
// that is assigned, and a view put back into what it is of take nothing out. W is a defect, C is right.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#ifndef DMibRunsGivenFunctionBeforeCompletion
#define DMibRunsGivenFunctionBeforeCompletion [[clang::annotate("malterlib-runs-given-function-before-completion")]]
#endif
#ifndef DMibWaitsForCompletion
#define DMibWaitsForCompletion [[clang::annotate("malterlib-waits-for-completion")]]
#endif
using NMib::fg_Move; bool fg_B(); void fg_Nop();
template <typename F> decltype(auto) fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f) { return _f(); }
template <typename F> decltype(auto) fg_InPlacePointer(DMibRunsGivenFunctionInPlace F *_f) { return (*_f)(); }
struct CErased { template <typename F> requires requires (F &_g) { _g(); } CErased(DMibKeepsArgument F &&_f) { (void)_f; } CErased(CErased const &); ~CErased(); void *m_p; }; inline CErased g_fKept = [] { };
struct CWaited { DMibWaitsForCompletion int f_Wait(); }; template <typename F> CWaited fg_Before(DMibRunsGivenFunctionBeforeCompletion F &&_f) { _f(); return {}; } CWaited fg_OtherWaited();
struct CElem { CElem *m_pParent; }; struct CElemMap { CElemMap(); CElemMap(CElemMap const &); ~CElemMap(); CElemMap &operator = (CElemMap const &); DMibReturnsPart() CElem &operator [] (int _i); CElem **m_p; };
struct CElemPtrMap { CElemPtrMap(); CElemPtrMap(CElemPtrMap const &); ~CElemPtrMap(); DMibReturnsPart() CElem **f_Find(int _i); CElem **m_p; };
inline CElemMap g_Map; inline CElemPtrMap g_PMap; inline CElem *g_pEl; inline CElem g_El; template <typename T> void fg_KeepsMap(DMibKeepsArgument T const &_m) { g_Map = _m; } void fg_Read(CElem const *_p);
struct CKey { CKey const *m_pUp; int m_n; }; extern CKey g_K; struct CG { CG *m_pUp; int m_n; }; struct CPt { CPt(); CPt &operator = (DMibKeepsArgument CG *_p); CG *m_p; }; struct CGc { CPt m_pUp; int m_n; };
template <typename t_CKey, typename t_CValue> struct DMibEntryContainer(t_CValue) TMp { TMp(); TMp(TMp const &); ~TMp(); template <typename F> DMibAddsEntry DMibReturnsPart() t_CValue &operator [] (F &&_Key); template <typename F> DMibGivesEntry t_CValue *f_FindEqual(F &&_Key); template <typename F> TMp &operator () (F &&_Key); t_CValue &operator * () const; template <typename F> void f_ForEach(F &&_f) { _f(*(t_CValue *)m_p); } void *m_p; };
template <typename T> struct DMibEntryContainer(T) TVc { TVc(); TVc(TVc const &); TVc(TVc &&); ~TVc(); TVc &operator = (TVc const &); TVc &operator = (TVc &&); DMibAddsEntry DMibReturnsPart() T &f_Insert(); DMibReturnsPart() T &operator [] (int _i); T *m_p; };
template <typename T> struct TOw { TOw(T *_p); ~TOw(); T &operator * () const; T *operator -> () const; T *m_p; }; struct CWs { TMp<int, CG> m_G; TMp<int, CGc> m_C; }; struct CBi { TVc<CG *> m_F; CG *m_pR; }; using MG = TMp<int, CG>; using MM = TMp<CKey const *, CG *>; inline MM g_MM; inline MG g_MG; inline TVc<CBi> g_VB; void fg_Us(CG *_p); inline CG *g_pG;
void n01() { MG G; auto f = [](MG &o_G, MM &o_M) { o_M[&g_K] = &o_G[1]; }; MM M; f(G, M); fg_Us(M[&g_K]); } // C a key that is a pointer
void n02() { MG G; auto f = [](MG &o_G, MM &o_M) { o_M[&g_K] = &o_G[1]; }; MM M; f(G, M); g_MM = M; } // W the same, copied out
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n03() { MG G; auto f = [](MG &o_G, MM &o_M) { o_M[&g_K] = &o_G[1]; }; MM M; f(G, M); g_pG = M[&g_K]; } // W the same, its content out
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n04() { MM M; { MG G; auto f = [](MG &o_G, MM &o_M) { o_M[&g_K] = &o_G[1]; }; f(G, M); } fg_Us(M[&g_K]); } // W the same, the map outlives it
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'G' ends with its scope, but what refers to it is kept here in 'M', which is declared in a scop{{.*}}
void n05() { MG G; auto f = [](MG &o_G, MM &o_M) { o_M[&g_K] = &o_G[1]; }; f(G, g_MM); } // W into a global map
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'G' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n06() { MG G; auto f = [](MG &o_G, MM &o_M) { auto p = (o_M[&g_K] = &o_G[1]); p->m_n = 1; }; MM M; f(G, M); } // C what is stored is used in the closure
void n07() { MG G; auto f = [](MG &o_G, MM &o_M) { auto p = (o_M[&g_K] = &o_G[1]); g_pG = p; }; MM M; f(G, M); } // W that is put into a global
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n08() { MG G; auto f = [](MG &o_G, MM &o_M) { o_M[&g_K] = &o_G[1]; o_G[2].m_pUp = *o_M.f_FindEqual(&g_K); }; MM M; f(G, M); } // C back into what it is a view of
void n09() { MG G; auto f = [](MG &o_G, MM &o_M) { o_M[&g_K] = &o_G[1]; o_G[2].m_pUp = *o_M.f_FindEqual(&g_K); }; MM M; f(G, M); g_MG = G; } // W that is copied out
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n10() { MG A; { MG G; auto f = [&](MG &o_G, MM &o_M) { o_M[&g_K] = &o_G[1]; A[2].m_pUp = *o_M.f_FindEqual(&g_K); }; MM M; f(G, M); } fg_Us(&A[2]); } // W into another map that outlives it
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n11() { MG A[2]; MM M; auto f = [](MG &o_G, MM &o_M) { o_M[&g_K] = &o_G[1]; o_G[2].m_pUp = *o_M.f_FindEqual(&g_K); }; for (auto &x : A) f(x, M); g_MM = M; } // W one map for each of two, in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n12() { MG Q; TMp<int, CGc> G; MM N; auto f = [&] { N[&g_K] = &Q[1]; G[1].m_pUp = *N.f_FindEqual(&g_K); }; f(); } // C by a pointer class
void n13() { MG G; TVc<CBi> B; auto f = [&](TVc<CG *> &&_f) { auto &g = G[1]; auto &b = B.f_Insert(); b.m_F = fg_Move(_f); b.m_pR = &g; }; f(TVc<CG *>()); fg_Us(B[0].m_pR); } // C a member beside it is assigned
void n14() { MG G; TVc<CBi> B; auto f = [&](TVc<CG *> &&_f) { auto &g = G[1]; auto &b = B.f_Insert(); b.m_F = fg_Move(_f); b.m_pR = &g; }; f(TVc<CG *>()); g_VB = B; } // W that, copied out
// CHECK-MESSAGES: :[[@LINE-1]]:133: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n15() { MG G; TVc<CBi> B; TVc<CBi> E; auto f = [&] { auto &b = B.f_Insert(); b.m_pR = &G[1]; }; f(); g_pG = B[0].m_pR; } // W that, the member moved out
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n16() { MG G; MM M; auto f = [&] { M[&g_K] = &G[1]; }; f(); M.f_ForEach([&](CG *&_p) { g_pG = _p; }); } // W given to a callback that lets it out
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n17() { TOw<CWs> p(new CWs); auto &W = *p; auto f = [](MG &o_G, MM &o_M) { o_M[&g_K] = &o_G[1]; o_G[2].m_pUp = *o_M.f_FindEqual(&g_K); }; MM M; f(W.m_G, M); W.m_G(1)[2].m_pUp = *M.f_FindEqual(&g_K); } // C an owner's object
