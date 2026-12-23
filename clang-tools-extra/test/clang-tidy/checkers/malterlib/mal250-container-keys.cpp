// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// A pointer given to a container as a key, by how the container writes the parameter, is no place to write to: a key can be a tree node, of a
// derived class, or lead to what the values are. W is a defect, C is right.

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
struct CTreeS { CTreeS *m_pUp; char const *m_pName; }; struct CTreeS2 : CTreeS { }; struct CLeadS { CNodeS *m_pNode; }; inline CTreeS g_T; inline CTreeS2 g_T2; inline CLeadS g_L; inline CTreeS *g_pT; template <typename t_CKey, typename t_CValue> struct DMibEntryContainer(t_CValue) TKeyed { TKeyed(); TKeyed(TKeyed const &); ~TKeyed(); template <typename F> DMibAddsEntry DMibReturnsPart() t_CValue &operator [] (F &&_Key); template <typename F> DMibGivesEntry t_CValue *f_Find(F &&_Key); DMibReturnsPart() t_CValue *f_At(t_CKey const &_Key); template <typename F, typename G> DMibReturnsPart() t_CValue *f_FindTo(F &&_Key, G &&_o); template <typename G> DMibReturnsPart() t_CValue *f_AtTo(t_CKey const &_Key, G &&_o); template <typename F, typename G> DMibReturnsPart() t_CValue *f_Between(F &&_From, G &&_To); template <typename F, typename G> DMibAddsEntry void f_Add(F &&_Key, G &&_Value); template <typename G> DMibReturnsPart() t_CValue *f_FindBy(int _iName, G &&_o); template <typename F> bool f_Has(F &&_Key) const; template <typename F> bool f_Out(F *_p) const; bool f_OutKey(t_CKey &_o) const; bool f_OutValue(t_CValue *_p) const; void *m_p; };
template <typename t_CData> struct DMibEntryContainer(t_CData) TListed { TListed(); TListed(TListed const &); ~TListed(); DMibAddsEntry DMibReturnsPart() t_CData &operator [] (int _i); template <typename G> DMibReturnsPart() t_CData *f_TryGet(int _i, G &&_o); t_CData *m_p; };
void n001() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M[&g_T]; } // C a tree node, by []
void n002() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M.f_Find(&g_T); } // C a tree node, found
void n003() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M.f_At(&g_T); } // C a tree node, by the key as written
void n004() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M.f_Has(&g_T); } // C a tree node, asked for
void n005() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); g_pN = M[&g_T]; } // W a tree node, goes on
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n006() { CNodesS G; TKeyed<CTreeS const *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M[&g_T]; } // C to const, by []
void n007() { CNodesS G; TKeyed<CTreeS const *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M.f_Find(&g_T); } // C to const, found
void n008() { CNodesS G; TKeyed<CTreeS const *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M.f_At(&g_T); } // C to const, by the key as written
void n009() { CNodesS G; TKeyed<CTreeS const *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M.f_Has(&g_T); } // C to const, asked for
void n010() { CNodesS G; TKeyed<CTreeS const *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); g_pN = M[&g_T]; } // W to const, goes on
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n011() { CNodesS G; TKeyed<CTreeS const *, CNodeS *> M; auto l = [&] { M[&g_T2] = &G[0]; }; l(); (void)M[&g_T2]; } // C derived, by []
void n012() { CNodesS G; TKeyed<CTreeS const *, CNodeS *> M; auto l = [&] { M[&g_T2] = &G[0]; }; l(); (void)M.f_Find(&g_T2); } // C derived, found
void n013() { CNodesS G; TKeyed<CTreeS const *, CNodeS *> M; auto l = [&] { M[&g_T2] = &G[0]; }; l(); (void)M.f_At(&g_T2); } // C derived, by the key as written
void n014() { CNodesS G; TKeyed<CTreeS const *, CNodeS *> M; auto l = [&] { M[&g_T2] = &G[0]; }; l(); (void)M.f_Has(&g_T2); } // C derived, asked for
void n015() { CNodesS G; TKeyed<CTreeS const *, CNodeS *> M; auto l = [&] { M[&g_T2] = &G[0]; }; l(); g_pN = M[&g_T2]; } // W derived, goes on
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n016() { CNodesS G; TKeyed<CLeadS *, CNodeS *> M; auto l = [&] { M[&g_L] = &G[0]; }; l(); (void)M[&g_L]; } // C leads to a value, by []
void n017() { CNodesS G; TKeyed<CLeadS *, CNodeS *> M; auto l = [&] { M[&g_L] = &G[0]; }; l(); (void)M.f_Find(&g_L); } // C leads to a value, found
void n018() { CNodesS G; TKeyed<CLeadS *, CNodeS *> M; auto l = [&] { M[&g_L] = &G[0]; }; l(); (void)M.f_At(&g_L); } // C leads to a value, by the key as written
void n019() { CNodesS G; TKeyed<CLeadS *, CNodeS *> M; auto l = [&] { M[&g_L] = &G[0]; }; l(); (void)M.f_Has(&g_L); } // C leads to a value, asked for
void n020() { CNodesS G; TKeyed<CLeadS *, CNodeS *> M; auto l = [&] { M[&g_L] = &G[0]; }; l(); g_pN = M[&g_L]; } // W leads to a value, goes on
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n021() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); M.f_OutValue(&g_pN); } // W a value out by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n022() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); M.f_Out(&g_pN); } // W a value out by a template
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n023() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); M.f_Out(&g_Node2); } // W into a class
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n024() { CTreeS T{}; TKeyed<CTreeS const *, CTreeS *> M; auto l = [&] { M[&g_T] = &T; }; l(); (void)M[&g_T]; } // C a tree node for each
void n025() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; CTreeS *p = &g_T; auto l = [&] { M[p] = &G[0]; }; l(); (void)M.f_At(p); } // C a variable
void n026() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; CTreeS *p = &g_T; auto l = [&] { M[p] = &G[0]; }; l(); g_pN = M[p]; } // W a variable, goes on
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n027() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M.f_FindTo(&g_T, &g_pN); } // W found, and copied to the second
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n028() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M.f_AtTo(&g_T, &g_pN); } // W the same after the key as written
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n029() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M.f_Between(&g_T, &g_T2); } // C two keys
void n030() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); M.f_Add(&g_T, &g_Node2); } // C a key and a value added
void n031() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M.f_FindBy(1, &g_pN); } // W found by another thing, and copied out
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n032() { CNodesS G; TListed<CNodeS *> V; auto l = [&] { V[0] = &G[0]; }; l(); (void)V.f_TryGet(0, &g_pN); } // W the same of a list
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'G' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n033() { CNodesS G; TKeyed<CTreeS *, CNodeS *> M; auto l = [&] { M[&g_T] = &G[0]; }; l(); (void)M.f_FindBy(1, &g_T); } // C a key given after another thing
