// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// The place of a store is reached by the result of a closure through locals that hold pointers. One that something can be put into in a way
// that isn't known counts as leaving. And what a container is given a pointer for: nothing gets out through one to const, or to what can't hold it.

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
struct CNodeS { CNodeS *m_pParent = nullptr; int m_nCount = 0; void f_Set(DMibKeepsArgument CNodeS *_p); CNodeS *m_a[2]; struct CIn { CNodeS *m_p; } m_In; }; struct CNodesS { CNodesS(); CNodesS(CNodesS const &); ~CNodesS(); DMibReturnsPart() CNodeS &operator [] (int _i); DMibReturnsPart() CNodeS *f_Find(int _i); void f_Add(DMibKeepsArgument CNodeS *_p); CNodeS *m_p; }; inline CNodesS g_NS; CNodeS fg_Make(DMibReturnsPart() CNodeS *_p);
struct CVw { CNodeS *m_p = nullptr; };
CNodeS *fg_Pt(DMibReturnsPart() CNodeS &_n); CNodeS *fg_PtU(CNodeS &_n);
struct CPtrsS { CPtrsS(); CPtrsS(CPtrsS const &); ~CPtrsS(); void f_Insert(DMibKeepsArgument CNodeS *_p); void f_Put(CNodeS *_p); DMibReturnsPart() CNodeS *&operator [] (int _i); CNodeS **m_p; }; struct CArr { CNodeS *m_a[2]; }; struct CTwoS { CNodeS *m_pA; CNodeS *m_pB; };
struct DMibEntryContainer(CNodeS) CBag { CBag(); CBag(CBag const &); ~CBag(); DMibReturnsPart() CNodeS &operator [] (int _i); bool f_CopyTo(CNodeS *_pOut) const; bool f_CopyPtr(CNodeS **_ppOut) const; bool f_Has(CNodeS const *_p) const; DMibKeepsEntries void f_Each(CNodeS **_ppOut); CNodeS *m_p; };
struct CKeyS { CKeyS const *m_pUp; int m_n; }; inline CKeyS g_Key; template <typename t_CKey, typename t_CValue> struct DMibEntryContainer(t_CValue) TBagP { TBagP(); TBagP(TBagP const &); ~TBagP(); template <typename F> DMibAddsEntry DMibReturnsPart() t_CValue &operator [] (F &&_Key); bool f_Out(CKeyS *_p) const; void *m_p; };
inline CNodeS g_Node2; inline CNodeS *g_pN; struct CUndL { void f_Add(CNodeS *_p); CNodeS *f_At(int _i); CNodeS *m_a[4]; };
void n001() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {}; CNodeS *b[2] = {}; a[0] = &((void)0, l)()[0]; b[0] = a[0]; a[1] = b[0]; b[0]->m_pParent = &R[0]; g_NS = H; } // W two arrays filled from each other
// CHECK-MESSAGES: :[[@LINE-1]]:189: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n002() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {}; CNodeS *b[2] = {}; CNodeS *c[2] = {}; a[0] = &((void)0, l)()[0]; b[0] = a[0]; c[0] = b[0]; a[1] = c[0]; c[0]->m_pParent = &R[0]; g_NS = H; } // W three
// CHECK-MESSAGES: :[[@LINE-1]]:221: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n003() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {}; auto &q = a; q[0] = &((void)0, l)()[0]; a[0]->m_pParent = &R[0]; g_NS = H; } // W an array filled through a reference
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n004() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CArr v{}; CArr w{}; v.m_a[1] = &((void)0, l)()[0]; w = v; w.m_a[1]->m_pParent = &R[0]; g_NS = H; } // W a struct assigned whole
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n005() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0], nullptr}; auto [x, y] = a; x->m_pParent = &R[0]; g_NS = H; } // W a binding by copy
// CHECK-MESSAGES: :[[@LINE-1]]:158: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n006() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CNodesS *a[1] = {&((void)0, l)()}; (*a[0])[0].m_pParent = &R[0]; g_NS = H; } // W the container by a pointer held
// CHECK-MESSAGES: :[[@LINE-1]]:138: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n007() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CNodeS *p = nullptr; auto &q = p; q = &((void)0, l)()[0]; p->m_pParent = &R[0]; g_NS = H; } // W a pointer written through a reference
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n008() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {}; auto &[x, y] = a; x = &((void)0, l)()[0]; a[0]->m_pParent = &R[0]; g_NS = H; } // W a binding written
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n009() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CUndL a; a.f_Add(&((void)0, l)()[0]); a.f_At(0)->m_pParent = &R[0]; g_NS = H; } // W a list that declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n010() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {}; CNodeS *b[2] = {}; (fg_B() ? a : b)[0] = &((void)0, l)()[0]; a[0]->m_pParent = &R[0]; g_NS = H; } // W one of two arrays
// CHECK-MESSAGES: :[[@LINE-1]]:178: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n011() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {}; CNodeS *b[2] = {}; a[0] = &((void)0, l)()[0]; b[0] = a[0]; a[1] = b[0]; b[0]->m_pParent = &R[0]; } // C others in the arrays
void n012() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {}; CNodeS *b[2] = {}; CNodeS *c[2] = {}; a[0] = &((void)0, l)()[0]; b[0] = a[0]; c[0] = b[0]; a[1] = c[0]; c[0]->m_pParent = &R[0]; } // C three
void n013() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; auto k = [&]() -> CNodesS { return H; }; auto r = ((void)0, k)(); auto &x = R[0]; auto &y = r[0]; y.m_pParent = &x; } // C the container copied out of the closure
void n014() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0], nullptr}; auto &q = a[0]; (void)q; a[0]->m_pParent = &R[0]; } // C only read through a reference
void n015() { CNodesS G; CBag M; auto l = [&] { M[0].m_pParent = &G[0]; }; l(); M.f_CopyTo(&g_Node2); } // W an entry copied to a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n016() { CNodesS G; CBag M; auto l = [&] { M[0].m_pParent = &G[0]; }; l(); M.f_CopyPtr(&g_pN); } // W a pointer copied to a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n017() { CNodesS G; CBag M; auto l = [&] { M[0].m_pParent = &G[0]; }; l(); M.f_Each(&g_pN); } // W by a function with a word for the entries
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n018() { CNodesS G; CBag M; auto l = [&] { M[0].m_pParent = &G[0]; }; l(); M.f_Has(&g_Node2); } // C a pointer to const
void n019() { CNodesS G; TBagP<CKeyS const *, CNodeS *> M; auto l = [&] { M[&g_Key] = &G[0]; }; l(); (void)M[&g_Key]; } // C a pointer to what cannot hold one
