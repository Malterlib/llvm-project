// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// A local container that a closure's result names, whose element is given a view: the ways to reach the element. W is a defect when the
// container goes on afterwards, C is right; "known" marks a line whose report differs from that.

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
// Each kind of way to the place: by the result of a closure, of one that is only called by its name, and directly.
void n001() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; a[0] = &((void)0, l)()[0]; a[0]->m_pParent = &R[0]; g_NS = H; } // W array, comma
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n002() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; a[0] = &((void)0, l)()[0]; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array, comma stays
void n003() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; a[0] = &l()[0]; a[0]->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: array, called
void n004() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; a[0] = &l()[0]; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array, called stays
void n005() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2]; a[0] = &H[0]; a[0]->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: array, direct
void n006() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2]; a[0] = &H[0]; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array, direct stays
void n007() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0], nullptr}; a[0]->m_pParent = &R[0]; g_NS = H; } // W array init, comma
// CHECK-MESSAGES: :[[@LINE-1]]:155: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n008() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0], nullptr}; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array init, comma stays
void n009() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&l()[0], nullptr}; a[0]->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: array init, called
void n010() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&l()[0], nullptr}; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array init, called stays
void n011() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2] = {&H[0], nullptr}; a[0]->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: array init, direct
void n012() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2] = {&H[0], nullptr}; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array init, direct stays
void n013() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw v; v.m_p = &((void)0, l)()[0]; v.m_p->m_pParent = &R[0]; g_NS = H; } // W struct, comma
// CHECK-MESSAGES: :[[@LINE-1]]:145: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n014() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw v; v.m_p = &((void)0, l)()[0]; v.m_p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: struct, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:145: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n015() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw v; v.m_p = &l()[0]; v.m_p->m_pParent = &R[0]; g_NS = H; } // W struct, called
// CHECK-MESSAGES: :[[@LINE-1]]:134: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n016() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw v; v.m_p = &l()[0]; v.m_p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: struct, called stays
// CHECK-MESSAGES: :[[@LINE-1]]:134: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n017() { CNodesS H; CNodesS R; CNodesS O; CVw v; v.m_p = &H[0]; v.m_p->m_pParent = &R[0]; g_NS = H; } // W struct, direct
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n018() { CNodesS H; CNodesS R; CNodesS O; CVw v; v.m_p = &H[0]; v.m_p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: struct, direct stays
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n019() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw v{&((void)0, l)()[0]}; v.m_p->m_pParent = &R[0]; g_NS = H; } // W struct init, comma
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n020() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw v{&((void)0, l)()[0]}; v.m_p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: struct init, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n021() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw v{&l()[0]}; v.m_p->m_pParent = &R[0]; g_NS = H; } // W struct init, called
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n022() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw v{&l()[0]}; v.m_p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: struct init, called stays
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n023() { CNodesS H; CNodesS R; CNodesS O; CVw v{&H[0]}; v.m_p->m_pParent = &R[0]; g_NS = H; } // W struct init, direct
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n024() { CNodesS H; CNodesS R; CNodesS O; CVw v{&H[0]}; v.m_p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: struct init, direct stays
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n025() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto &[a, b, c, d] = ((void)0, l)()[0]; a = &R[0]; g_NS = H; } // W binding, comma
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n026() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto &[a, b, c, d] = ((void)0, l)()[0]; a = &R[0]; (void)H[0].m_nCount; } // known, right but reported: binding, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n027() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto &[a, b, c, d] = l()[0]; a = &R[0]; g_NS = H; } // known, a DEFECT that is silent: binding, called
void n028() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto &[a, b, c, d] = l()[0]; a = &R[0]; (void)H[0].m_nCount; } // C binding, called stays
void n029() { CNodesS H; CNodesS R; CNodesS O; auto &[a, b, c, d] = H[0]; a = &R[0]; g_NS = H; } // known, a DEFECT that is silent: binding, direct
void n030() { CNodesS H; CNodesS R; CNodesS O; auto &[a, b, c, d] = H[0]; a = &R[0]; (void)H[0].m_nCount; } // C binding, direct stays
void n031() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; fg_Pt(((void)0, l)()[0])->m_pParent = &R[0]; g_NS = H; } // W part function, comma
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n032() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; fg_Pt(((void)0, l)()[0])->m_pParent = &R[0]; (void)H[0].m_nCount; } // C part function, comma stays
void n033() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; fg_Pt(l()[0])->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: part function, called
void n034() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; fg_Pt(l()[0])->m_pParent = &R[0]; (void)H[0].m_nCount; } // C part function, called stays
void n035() { CNodesS H; CNodesS R; CNodesS O; fg_Pt(H[0])->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: part function, direct
void n036() { CNodesS H; CNodesS R; CNodesS O; fg_Pt(H[0])->m_pParent = &R[0]; (void)H[0].m_nCount; } // C part function, direct stays
void n037() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; fg_PtU(((void)0, l)()[0])->m_pParent = &R[0]; g_NS = H; } // W undeclared function, comma
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n038() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; fg_PtU(((void)0, l)()[0])->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: undeclared function, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n039() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; fg_PtU(l()[0])->m_pParent = &R[0]; g_NS = H; } // W undeclared function, called
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n040() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; fg_PtU(l()[0])->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: undeclared function, called stays
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n041() { CNodesS H; CNodesS R; CNodesS O; fg_PtU(H[0])->m_pParent = &R[0]; g_NS = H; } // W undeclared function, direct
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n042() { CNodesS H; CNodesS R; CNodesS O; fg_PtU(H[0])->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: undeclared function, direct stays
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n043() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (fg_B() ? ((void)0, l)()[0] : O[0]).m_pParent = &R[0]; g_NS = H; } // W conditional, comma
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n044() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (fg_B() ? ((void)0, l)()[0] : O[0]).m_pParent = &R[0]; (void)H[0].m_nCount; } // C conditional, comma stays
void n045() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (fg_B() ? l()[0] : O[0]).m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: conditional, called
void n046() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (fg_B() ? l()[0] : O[0]).m_pParent = &R[0]; (void)H[0].m_nCount; } // C conditional, called stays
void n047() { CNodesS H; CNodesS R; CNodesS O; (fg_B() ? H[0] : O[0]).m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: conditional, direct
void n048() { CNodesS H; CNodesS R; CNodesS O; (fg_B() ? H[0] : O[0]).m_pParent = &R[0]; (void)H[0].m_nCount; } // C conditional, direct stays
void n049() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *k[1] = {&((void)0, l)()[0]}; for (auto *e : k) e->m_pParent = &R[0]; g_NS = H; } // W range for, comma
// CHECK-MESSAGES: :[[@LINE-1]]:161: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n050() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *k[1] = {&((void)0, l)()[0]}; for (auto *e : k) e->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: range for, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:161: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n051() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *k[1] = {&l()[0]}; for (auto *e : k) e->m_pParent = &R[0]; g_NS = H; } // W range for, called
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n052() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *k[1] = {&l()[0]}; for (auto *e : k) e->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: range for, called stays
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n053() { CNodesS H; CNodesS R; CNodesS O; CNodeS *k[1] = {&H[0]}; for (auto *e : k) e->m_pParent = &R[0]; g_NS = H; } // W range for, direct
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n054() { CNodesS H; CNodesS R; CNodesS O; CNodeS *k[1] = {&H[0]}; for (auto *e : k) e->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: range for, direct stays
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n055() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_a[0] = &R[0]; g_NS = H; } // W member array, comma
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n056() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_a[0] = &R[0]; (void)H[0].m_nCount; } // C member array, comma stays
void n057() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; l()[0].m_a[0] = &R[0]; g_NS = H; } // known, a DEFECT that is silent: member array, called
void n058() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; l()[0].m_a[0] = &R[0]; (void)H[0].m_nCount; } // C member array, called stays
void n059() { CNodesS H; CNodesS R; CNodesS O; H[0].m_a[0] = &R[0]; g_NS = H; } // known, a DEFECT that is silent: member array, direct
void n060() { CNodesS H; CNodesS R; CNodesS O; H[0].m_a[0] = &R[0]; (void)H[0].m_nCount; } // C member array, direct stays
void n061() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (&((void)0, l)()[0] + 1)->m_pParent = &R[0]; g_NS = H; } // W pointer step, comma
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n062() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (&((void)0, l)()[0] + 1)->m_pParent = &R[0]; (void)H[0].m_nCount; } // C pointer step, comma stays
void n063() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (&l()[0] + 1)->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: pointer step, called
void n064() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (&l()[0] + 1)->m_pParent = &R[0]; (void)H[0].m_nCount; } // C pointer step, called stays
void n065() { CNodesS H; CNodesS R; CNodesS O; (&H[0] + 1)->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: pointer step, direct
void n066() { CNodesS H; CNodesS R; CNodesS O; (&H[0] + 1)->m_pParent = &R[0]; (void)H[0].m_nCount; } // C pointer step, direct stays
void n067() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; static CNodeS *p; p = &((void)0, l)()[0]; p->m_pParent = &R[0]; g_NS = H; } // W static pointer, comma
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: 'H' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:148: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n068() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; static CNodeS *p; p = &((void)0, l)()[0]; p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: static pointer, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: 'H' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:148: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n069() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; static CNodeS *p; p = &l()[0]; p->m_pParent = &R[0]; g_NS = H; } // W static pointer, called
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: 'H' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:137: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n070() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; static CNodeS *p; p = &l()[0]; p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: static pointer, called stays
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: 'H' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:137: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n071() { CNodesS H; CNodesS R; CNodesS O; static CNodeS *p; p = &H[0]; p->m_pParent = &R[0]; g_NS = H; } // W static pointer, direct
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'H' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:92: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n072() { CNodesS H; CNodesS R; CNodesS O; static CNodeS *p; p = &H[0]; p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: static pointer, direct stays
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'H' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:92: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n073() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((CNodeS *)(void *)&((void)0, l)()[0])->m_pParent = &R[0]; g_NS = H; } // W cast, comma
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n074() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((CNodeS *)(void *)&((void)0, l)()[0])->m_pParent = &R[0]; (void)H[0].m_nCount; } // C cast, comma stays
void n075() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((CNodeS *)(void *)&l()[0])->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: cast, called
void n076() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((CNodeS *)(void *)&l()[0])->m_pParent = &R[0]; (void)H[0].m_nCount; } // C cast, called stays
void n077() { CNodesS H; CNodesS R; CNodesS O; ((CNodeS *)(void *)&H[0])->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: cast, direct
void n078() { CNodesS H; CNodesS R; CNodesS O; ((CNodeS *)(void *)&H[0])->m_pParent = &R[0]; (void)H[0].m_nCount; } // C cast, direct stays
// The same without the store: nothing is kept.
void n079() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; a[0] = &((void)0, l)()[0]; a[0]->m_pParent; g_NS = H; } // C array, comma
void n080() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0], nullptr}; a[0]->m_pParent; g_NS = H; } // C array init, comma
void n081() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw v; v.m_p = &((void)0, l)()[0]; v.m_p->m_pParent; g_NS = H; } // C struct, comma
void n082() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw v{&((void)0, l)()[0]}; v.m_p->m_pParent; g_NS = H; } // C struct init, comma
void n083() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto &[a, b, c, d] = ((void)0, l)()[0]; (void)a; g_NS = H; } // C binding, comma
void n084() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; fg_Pt(((void)0, l)()[0])->m_pParent; g_NS = H; } // C part function, comma
void n085() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; fg_PtU(((void)0, l)()[0])->m_pParent; g_NS = H; } // C undeclared function, comma
void n086() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (fg_B() ? ((void)0, l)()[0] : O[0]).m_pParent; g_NS = H; } // C conditional, comma
void n087() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *k[1] = {&((void)0, l)()[0]}; for (auto *e : k) e->m_pParent; g_NS = H; } // C range for, comma
void n088() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_a[0]; g_NS = H; } // C member array, comma
void n089() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (&((void)0, l)()[0] + 1)->m_pParent; g_NS = H; } // C pointer step, comma
void n090() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; static CNodeS *p; p = &((void)0, l)()[0]; p->m_pParent; g_NS = H; } // known, right but reported: static pointer, comma
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: 'H' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n091() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((CNodeS *)(void *)&((void)0, l)()[0])->m_pParent; g_NS = H; } // C cast, comma
// Pointers that are held in an array, an object or a list, and bindings of them.
void n092() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2][2]; a[0][1] = &((void)0, l)()[0]; a[0][1]->m_pParent = &R[0]; g_NS = H; } // W two arrays, comma
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n093() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2][2]; a[0][1] = &((void)0, l)()[0]; a[0][1]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C two arrays, comma stays
void n094() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CNodeS *a[2][2]; a[0][1] = &l()[0]; a[0][1]->m_pParent = &R[0]; g_NS = H; } // W two arrays, tested
// CHECK-MESSAGES: :[[@LINE-1]]:177: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n095() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CNodeS *a[2][2]; a[0][1] = &l()[0]; a[0][1]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C two arrays, tested stays
void n096() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2][2]; a[0][1] = &l()[0]; a[0][1]->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: two arrays, called
void n097() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2][2]; a[0][1] = &l()[0]; a[0][1]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C two arrays, called stays
void n098() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2][2]; a[0][1] = &H[0]; a[0][1]->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: two arrays, direct
void n099() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2][2]; a[0][1] = &H[0]; a[0][1]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C two arrays, direct stays
void n100() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr a; a.m_a[0] = &((void)0, l)()[0]; a.m_a[0]->m_pParent = &R[0]; g_NS = H; } // W array in a struct, comma
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n101() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr a; a.m_a[0] = &((void)0, l)()[0]; a.m_a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array in a struct, comma stays
void n102() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CArr a; a.m_a[0] = &l()[0]; a.m_a[0]->m_pParent = &R[0]; g_NS = H; } // W array in a struct, tested
// CHECK-MESSAGES: :[[@LINE-1]]:170: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n103() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CArr a; a.m_a[0] = &l()[0]; a.m_a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array in a struct, tested stays
void n104() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr a; a.m_a[0] = &l()[0]; a.m_a[0]->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: array in a struct, called
void n105() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr a; a.m_a[0] = &l()[0]; a.m_a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array in a struct, called stays
void n106() { CNodesS H; CNodesS R; CNodesS O; CArr a; a.m_a[0] = &H[0]; a.m_a[0]->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: array in a struct, direct
void n107() { CNodesS H; CNodesS R; CNodesS O; CArr a; a.m_a[0] = &H[0]; a.m_a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array in a struct, direct stays
void n108() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CTwoS a[2]; a[1].m_pA = &((void)0, l)()[0]; a[1].m_pA->m_pParent = &R[0]; g_NS = H; } // W struct in an array, comma
// CHECK-MESSAGES: :[[@LINE-1]]:158: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n109() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CTwoS a[2]; a[1].m_pA = &((void)0, l)()[0]; a[1].m_pA->m_pParent = &R[0]; (void)H[0].m_nCount; } // C struct in an array, comma stays
void n110() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CTwoS a[2]; a[1].m_pA = &l()[0]; a[1].m_pA->m_pParent = &R[0]; g_NS = H; } // W struct in an array, tested
// CHECK-MESSAGES: :[[@LINE-1]]:176: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n111() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CTwoS a[2]; a[1].m_pA = &l()[0]; a[1].m_pA->m_pParent = &R[0]; (void)H[0].m_nCount; } // C struct in an array, tested stays
void n112() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CTwoS a[2]; a[1].m_pA = &l()[0]; a[1].m_pA->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: struct in an array, called
void n113() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CTwoS a[2]; a[1].m_pA = &l()[0]; a[1].m_pA->m_pParent = &R[0]; (void)H[0].m_nCount; } // C struct in an array, called stays
void n114() { CNodesS H; CNodesS R; CNodesS O; CTwoS a[2]; a[1].m_pA = &H[0]; a[1].m_pA->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: struct in an array, direct
void n115() { CNodesS H; CNodesS R; CNodesS O; CTwoS a[2]; a[1].m_pA = &H[0]; a[1].m_pA->m_pParent = &R[0]; (void)H[0].m_nCount; } // C struct in an array, direct stays
void n116() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CPtrsS a; a.f_Insert(&((void)0, l)()[0]); a[0]->m_pParent = &R[0]; g_NS = H; } // W list by insert, comma
// CHECK-MESSAGES: :[[@LINE-1]]:151: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n117() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CPtrsS a; a.f_Insert(&((void)0, l)()[0]); a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: list by insert, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:151: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n118() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CPtrsS a; a.f_Insert(&l()[0]); a[0]->m_pParent = &R[0]; g_NS = H; } // W list by insert, tested
// CHECK-MESSAGES: :[[@LINE-1]]:169: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n119() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CPtrsS a; a.f_Insert(&l()[0]); a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: list by insert, tested stays
// CHECK-MESSAGES: :[[@LINE-1]]:169: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n120() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CPtrsS a; a.f_Insert(&l()[0]); a[0]->m_pParent = &R[0]; g_NS = H; } // W list by insert, called
// CHECK-MESSAGES: :[[@LINE-1]]:140: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n121() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CPtrsS a; a.f_Insert(&l()[0]); a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: list by insert, called stays
// CHECK-MESSAGES: :[[@LINE-1]]:140: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n122() { CNodesS H; CNodesS R; CNodesS O; CPtrsS a; a.f_Insert(&H[0]); a[0]->m_pParent = &R[0]; g_NS = H; } // W list by insert, direct
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n123() { CNodesS H; CNodesS R; CNodesS O; CPtrsS a; a.f_Insert(&H[0]); a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: list by insert, direct stays
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n124() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CPtrsS a; a.f_Put(&((void)0, l)()[0]); a[0]->m_pParent = &R[0]; g_NS = H; } // W list by an undeclared insert, comma
// CHECK-MESSAGES: :[[@LINE-1]]:148: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n125() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CPtrsS a; a.f_Put(&((void)0, l)()[0]); a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: list by an undeclared insert, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:148: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n126() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CPtrsS a; a.f_Put(&l()[0]); a[0]->m_pParent = &R[0]; g_NS = H; } // W list by an undeclared insert, tested
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n127() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CPtrsS a; a.f_Put(&l()[0]); a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: list by an undeclared insert, tested stays
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n128() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CPtrsS a; a.f_Put(&l()[0]); a[0]->m_pParent = &R[0]; g_NS = H; } // W list by an undeclared insert, called
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n129() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CPtrsS a; a.f_Put(&l()[0]); a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: list by an undeclared insert, called stays
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n130() { CNodesS H; CNodesS R; CNodesS O; CPtrsS a; a.f_Put(&H[0]); a[0]->m_pParent = &R[0]; g_NS = H; } // W list by an undeclared insert, direct
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n131() { CNodesS H; CNodesS R; CNodesS O; CPtrsS a; a.f_Put(&H[0]); a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: list by an undeclared insert, direct stays
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n132() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CPtrsS a; a[0] = &((void)0, l)()[0]; a[0]->m_pParent = &R[0]; g_NS = H; } // W list by index, comma
// CHECK-MESSAGES: :[[@LINE-1]]:146: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n133() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CPtrsS a; a[0] = &((void)0, l)()[0]; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: list by index, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:146: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n134() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CPtrsS a; a[0] = &l()[0]; a[0]->m_pParent = &R[0]; g_NS = H; } // W list by index, tested
// CHECK-MESSAGES: :[[@LINE-1]]:164: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n135() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CPtrsS a; a[0] = &l()[0]; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: list by index, tested stays
// CHECK-MESSAGES: :[[@LINE-1]]:164: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n136() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CPtrsS a; a[0] = &l()[0]; a[0]->m_pParent = &R[0]; g_NS = H; } // W list by index, called
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n137() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CPtrsS a; a[0] = &l()[0]; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: list by index, called stays
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n138() { CNodesS H; CNodesS R; CNodesS O; CPtrsS a; a[0] = &H[0]; a[0]->m_pParent = &R[0]; g_NS = H; } // W list by index, direct
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n139() { CNodesS H; CNodesS R; CNodesS O; CPtrsS a; a[0] = &H[0]; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: list by index, direct stays
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n140() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto [p, q] = CTwoS{&((void)0, l)()[0], nullptr}; p->m_pParent = &R[0]; g_NS = H; } // W binding by value, comma
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n141() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto [p, q] = CTwoS{&((void)0, l)()[0], nullptr}; p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: binding by value, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n142() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); auto [p, q] = CTwoS{&l()[0], nullptr}; p->m_pParent = &R[0]; g_NS = H; } // W binding by value, tested
// CHECK-MESSAGES: :[[@LINE-1]]:174: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n143() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); auto [p, q] = CTwoS{&l()[0], nullptr}; p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: binding by value, tested stays
// CHECK-MESSAGES: :[[@LINE-1]]:174: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n144() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto [p, q] = CTwoS{&l()[0], nullptr}; p->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: binding by value, called
void n145() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto [p, q] = CTwoS{&l()[0], nullptr}; p->m_pParent = &R[0]; (void)H[0].m_nCount; } // C binding by value, called stays
void n146() { CNodesS H; CNodesS R; CNodesS O; auto [p, q] = CTwoS{&H[0], nullptr}; p->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: binding by value, direct
void n147() { CNodesS H; CNodesS R; CNodesS O; auto [p, q] = CTwoS{&H[0], nullptr}; p->m_pParent = &R[0]; (void)H[0].m_nCount; } // C binding by value, direct stays
void n148() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0], nullptr}; auto &[p, q] = a; p->m_pParent = &R[0]; g_NS = H; } // W binding of an array, comma
// CHECK-MESSAGES: :[[@LINE-1]]:170: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n149() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0], nullptr}; auto &[p, q] = a; p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: binding of an array, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:170: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n150() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CNodeS *a[2] = {&l()[0], nullptr}; auto &[p, q] = a; p->m_pParent = &R[0]; g_NS = H; } // W binding of an array, tested
// CHECK-MESSAGES: :[[@LINE-1]]:188: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n151() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CNodeS *a[2] = {&l()[0], nullptr}; auto &[p, q] = a; p->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: binding of an array, tested stays
// CHECK-MESSAGES: :[[@LINE-1]]:188: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n152() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&l()[0], nullptr}; auto &[p, q] = a; p->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: binding of an array, called
void n153() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&l()[0], nullptr}; auto &[p, q] = a; p->m_pParent = &R[0]; (void)H[0].m_nCount; } // C binding of an array, called stays
void n154() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2] = {&H[0], nullptr}; auto &[p, q] = a; p->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: binding of an array, direct
void n155() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2] = {&H[0], nullptr}; auto &[p, q] = a; p->m_pParent = &R[0]; (void)H[0].m_nCount; } // C binding of an array, direct stays
void n156() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; CNodeS *p = &((void)0, l)()[0]; a[0] = p; a[0]->m_pParent = &R[0]; g_NS = H; } // W array through a pointer, comma
// CHECK-MESSAGES: :[[@LINE-1]]:165: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n157() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; CNodeS *p = &((void)0, l)()[0]; a[0] = p; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array through a pointer, comma stays
void n158() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CNodeS *a[2]; CNodeS *p = &l()[0]; a[0] = p; a[0]->m_pParent = &R[0]; g_NS = H; } // W array through a pointer, tested
// CHECK-MESSAGES: :[[@LINE-1]]:183: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n159() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CNodeS *a[2]; CNodeS *p = &l()[0]; a[0] = p; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array through a pointer, tested stays
void n160() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; CNodeS *p = &l()[0]; a[0] = p; a[0]->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: array through a pointer, called
void n161() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; CNodeS *p = &l()[0]; a[0] = p; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array through a pointer, called stays
void n162() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2]; CNodeS *p = &H[0]; a[0] = p; a[0]->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: array through a pointer, direct
void n163() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2]; CNodeS *p = &H[0]; a[0] = p; a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array through a pointer, direct stays
void n164() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0]}; CNodeS *b[2]; b[1] = a[0]; b[1]->m_pParent = &R[0]; g_NS = H; } // W array through an array, comma
// CHECK-MESSAGES: :[[@LINE-1]]:173: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n165() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0]}; CNodeS *b[2]; b[1] = a[0]; b[1]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: array through an array, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:173: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n166() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CNodeS *a[2] = {&l()[0]}; CNodeS *b[2]; b[1] = a[0]; b[1]->m_pParent = &R[0]; g_NS = H; } // W array through an array, tested
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n167() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CNodeS *a[2] = {&l()[0]}; CNodeS *b[2]; b[1] = a[0]; b[1]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: array through an array, tested stays
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n168() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&l()[0]}; CNodeS *b[2]; b[1] = a[0]; b[1]->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: array through an array, called
void n169() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&l()[0]}; CNodeS *b[2]; b[1] = a[0]; b[1]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array through an array, called stays
void n170() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2] = {&H[0]}; CNodeS *b[2]; b[1] = a[0]; b[1]->m_pParent = &R[0]; g_NS = H; } // known, a DEFECT that is silent: array through an array, direct
void n171() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2] = {&H[0]}; CNodeS *b[2]; b[1] = a[0]; b[1]->m_pParent = &R[0]; (void)H[0].m_nCount; } // C array through an array, direct stays
void n172() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; auto f = [&] { a[0] = &((void)0, l)()[0]; }; f(); a[0]->m_pParent = &R[0]; g_NS = H; } // W array filled in a closure, comma
// CHECK-MESSAGES: :[[@LINE-1]]:173: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n173() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; auto f = [&] { a[0] = &((void)0, l)()[0]; }; f(); a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: array filled in a closure, comma stays
// CHECK-MESSAGES: :[[@LINE-1]]:173: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n174() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CNodeS *a[2]; auto f = [&] { a[0] = &l()[0]; }; f(); a[0]->m_pParent = &R[0]; g_NS = H; } // W array filled in a closure, tested
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n175() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CNodeS *a[2]; auto f = [&] { a[0] = &l()[0]; }; f(); a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: array filled in a closure, tested stays
// CHECK-MESSAGES: :[[@LINE-1]]:191: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n176() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; auto f = [&] { a[0] = &l()[0]; }; f(); a[0]->m_pParent = &R[0]; g_NS = H; } // W array filled in a closure, called
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n177() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2]; auto f = [&] { a[0] = &l()[0]; }; f(); a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: array filled in a closure, called stays
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n178() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2]; auto f = [&] { a[0] = &H[0]; }; f(); a[0]->m_pParent = &R[0]; g_NS = H; } // W array filled in a closure, direct
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n179() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2]; auto f = [&] { a[0] = &H[0]; }; f(); a[0]->m_pParent = &R[0]; (void)H[0].m_nCount; } // known, right but reported: array filled in a closure, direct stays
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n180() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0], nullptr}; CNodeS N[2]; N[0].m_pParent = &R[0]; (void)a; g_NS = H; } // C array of another, comma
void n181() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0], nullptr}; CNodeS N[2]; N[0].m_pParent = &R[0]; (void)a; (void)H[0].m_nCount; } // C array of another, comma stays
void n182() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CNodeS *a[2] = {&l()[0], nullptr}; CNodeS N[2]; N[0].m_pParent = &R[0]; (void)a; g_NS = H; } // C array of another, tested
void n183() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); CNodeS *a[2] = {&l()[0], nullptr}; CNodeS N[2]; N[0].m_pParent = &R[0]; (void)a; (void)H[0].m_nCount; } // C array of another, tested stays
void n184() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&l()[0], nullptr}; CNodeS N[2]; N[0].m_pParent = &R[0]; (void)a; g_NS = H; } // C array of another, called
void n185() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&l()[0], nullptr}; CNodeS N[2]; N[0].m_pParent = &R[0]; (void)a; (void)H[0].m_nCount; } // C array of another, called stays
void n186() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2] = {&H[0], nullptr}; CNodeS N[2]; N[0].m_pParent = &R[0]; (void)a; g_NS = H; } // C array of another, direct
void n187() { CNodesS H; CNodesS R; CNodesS O; CNodeS *a[2] = {&H[0], nullptr}; CNodeS N[2]; N[0].m_pParent = &R[0]; (void)a; (void)H[0].m_nCount; } // C array of another, direct stays
void n188() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto i0 = [&]() -> int { return 0; }; O[((void)0, i0)()].m_pParent = &R[0]; (void)((void)0, l)(); g_NS = H; } // C an index by a result, comma
void n189() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto i0 = [&]() -> int { return 0; }; O[((void)0, i0)()].m_pParent = &R[0]; (void)((void)0, l)(); (void)H[0].m_nCount; } // C an index by a result, comma stays
void n190() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); auto i0 = [&]() -> int { return 0; }; O[((void)0, i0)()].m_pParent = &R[0]; (void)l(); g_NS = H; } // C an index by a result, tested
void n191() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (&l != nullptr) fg_Nop(); auto i0 = [&]() -> int { return 0; }; O[((void)0, i0)()].m_pParent = &R[0]; (void)l(); (void)H[0].m_nCount; } // C an index by a result, tested stays
void n192() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto i0 = [&]() -> int { return 0; }; O[((void)0, i0)()].m_pParent = &R[0]; (void)l(); g_NS = H; } // C an index by a result, called
void n193() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto i0 = [&]() -> int { return 0; }; O[((void)0, i0)()].m_pParent = &R[0]; (void)l(); (void)H[0].m_nCount; } // C an index by a result, called stays
void n194() { CNodesS H; CNodesS R; CNodesS O; auto i0 = [&]() -> int { return 0; }; O[((void)0, i0)()].m_pParent = &R[0]; (void)H; g_NS = H; } // C an index by a result, direct
void n195() { CNodesS H; CNodesS R; CNodesS O; auto i0 = [&]() -> int { return 0; }; O[((void)0, i0)()].m_pParent = &R[0]; (void)H; (void)H[0].m_nCount; } // C an index by a result, direct stays
