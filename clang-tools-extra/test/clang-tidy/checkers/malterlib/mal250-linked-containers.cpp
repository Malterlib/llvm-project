// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// Local containers whose elements refer to each other's: a view that an element is given stays while nothing is taken out of any of them.
// W is a defect, C is right.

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
struct CNode { CNode *m_pParent = nullptr; int m_nCount = 0; int f_Count() const; void f_Reset(); };
struct CNodes { CNodes(); CNodes(CNodes const &); ~CNodes(); DMibReturnsPart() CNode &operator [] (int _i); DMibReturnsPart() CNode *begin(); DMibReturnsPart() CNode *end(); int f_GetLen() const; bool f_IsEmpty() const; void f_Clear(); void f_Sort(); CNode *m_p; };
int fg_Sum(CNodes const &_n); int fg_SumOf(CNode const &_n); void fg_ReadP(CNode const *_p); void fg_ReadC(DMibReturnsPart() CNode const *_p); void fg_Change(CNode &_n); void fg_Log(int _i);
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: '_p' is declared to be what 'fg_ReadC' returns a part of (DMibReturnsPart), but 'fg_ReadC' retu{{.*}}
struct CNodePtrs { CNodePtrs(); CNodePtrs(CNodePtrs const &); ~CNodePtrs(); void f_Insert(DMibKeepsArgument CNode *_p); DMibReturnsPart() CNode *&operator [] (int _i); CNode **m_p; }; inline CNodes g_Nodes;
struct CNodesX { CNodesX(); CNodesX(CNodesX const &); ~CNodesX(); CNodesX &operator = (CNodesX const &); DMibReturnsPart() CNode &operator [] (int _i); CNode f_Extract(int _i); CNode *f_Release(int _i); DMibReturnsPart() CNode *f_Find(int _i); CNode *m_p; }; inline CNodesX g_NodesX; inline CNode g_Node; inline CNode *g_pNode; void fg_Fill(CNodesX const &_From, CNodesX &o_To); struct CPairN { CNode *m_pA; CNode *m_pB; }; struct COrder { COrder(DMibKeepsArgument CNode *_p); ~COrder(); CNode *m_p; }; CNodesX fg_Made(CNodesX const &_n);
// What is only read or changed here: a function that declares nothing is lent it.
void n001() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); } // C nothing
void n002() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_Log(Nodes[0].m_nCount); } // C count field
void n003() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_Log(Nodes.f_GetLen()); } // C len
void n004() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_Log(Nodes[0].f_Count()); } // C const member
void n005() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); for (auto &N : Nodes) fg_Log(N.m_nCount); } // C range for, field
void n006() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); for (auto &N : Nodes) if (N.m_pParent) fg_Nop(); } // C range for, parent tested
void n007() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); for (auto &N : Nodes) if (N.m_pParent) fg_Log(N.m_pParent->m_nCount); } // C range for, parent field
void n008() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); for (auto &N : Nodes) if (N.m_pParent) ++N.m_pParent->m_nCount; } // C range for, parent changed
void n009() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); for (CNode *p = &Nodes[0]; p; p = p->m_pParent) fg_Log(p->m_nCount); } // C walk up
void n010() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_Log(fg_Sum(Nodes)); } // C whole by const&
void n011() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_Log(fg_SumOf(Nodes[0])); } // C element by const&
void n012() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_ReadP(&Nodes[0]); } // C element by const*
void n013() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_ReadP(Nodes[0].m_pParent); } // C parent by const*
void n014() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_Log(fg_SumOf(*Nodes[0].m_pParent)); } // C parent by const&
void n015() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_Change(Nodes[0]); } // C element by &
void n016() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_Log(Nodes[0].m_pParent->f_Count()); } // C const member of parent
void n017() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); Nodes[0].m_pParent->f_Reset(); } // C member of parent
void n018() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); Nodes.f_Sort(); } // C sorted
void n019() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); Nodes.f_Clear(); } // C cleared
void n020() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); auto f2 = [&] { fg_Log(Nodes[0].m_nCount); }; f2(); } // C read in a second closure
void n021() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); auto f2 = [&] { return Nodes[0].m_pParent->m_nCount; }; fg_Log(f2()); } // C parent read in a second closure
void n022() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_Log(Nodes[0].m_nCount); return; } // C count returned
void n023() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); CNode N = Nodes[0]; fg_Log(N.m_nCount); } // C local copy of element
void n024() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); CNodes Other = Nodes; fg_Log(Other.f_GetLen()); } // C local copy of whole
void n025() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); CNode *p = Nodes[0].m_pParent; fg_Log(p->m_nCount); } // C parent in local
void n026() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); if (Nodes[0].m_pParent == &Roots[1]) fg_Nop(); } // C compared
void n027() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); Nodes[0].m_pParent = nullptr; } // C reset
void n028() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_InPlace([&] { fg_Log(Nodes[0].m_nCount); }); } // C in a runner
void n029() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fg_InPlace([&] { fg_Log(Nodes[0].m_pParent->m_nCount); }); } // C parent in a runner
void n030() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fLink(1); fLink(2); Nodes[2].m_pParent = Nodes[1].m_pParent; } // C relinked in a closure
void n031() { CNodes Nodes; CNodes Roots; auto fLink = [&](int i) { Nodes[i].m_pParent = &Roots[0]; }; fg_Log(fg_Sum(Nodes)); fLink(1); } // C goes out before, refilled
void n032() { CNodes Nodes; auto fLink = [&](int i) { Nodes[i].m_pParent = &Nodes[0]; }; fLink(1); for (auto &N : Nodes) if (N.m_pParent) fg_Log(N.m_pParent->m_nCount); } // C siblings
// Two or three containers that refer to each other, an order list.
void n033() { CNodes A; CNodes B; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &A[0]; }; l(); } // C two-way, just called
void n034() { CNodes A; CNodes B; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &A[0]; }; ((void)0, l)(); } // C two-way, comma
void n035() { CNodes A; CNodes B; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &A[0]; }; fg_InPlace(l); } // C two-way, runner
void n036() { CNodes A; CNodes B; auto l = [&] { A[0].m_pParent = &B[0]; }; auto m = [&] { B[0].m_pParent = &A[0]; }; l(); m(); } // C two closures, two-way, just called
void n037() { CNodes A; CNodes B; auto l = [&] { A[0].m_pParent = &B[0]; }; auto m = [&] { B[0].m_pParent = &A[0]; }; ((void)0, l)(); m(); } // C two closures, two-way, comma
void n038() { CNodes A; CNodes B; auto l = [&] { A[0].m_pParent = &B[0]; }; auto m = [&] { B[0].m_pParent = &A[0]; }; fg_InPlace(l); m(); } // C two closures, two-way, runner
void n039() { CNodes A; CNodes B; CNodes C; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &C[0]; }; l(); } // C chain, declared a b c, just called
void n040() { CNodes A; CNodes B; CNodes C; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &C[0]; }; ((void)0, l)(); } // C chain, declared a b c, comma
void n041() { CNodes A; CNodes B; CNodes C; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &C[0]; }; fg_InPlace(l); } // C chain, declared a b c, runner
void n042() { CNodes A; CNodes B; CNodes C; auto l = [&] { C[0].m_pParent = &B[0]; B[0].m_pParent = &A[0]; }; l(); } // C chain the other way, just called
void n043() { CNodes A; CNodes B; CNodes C; auto l = [&] { C[0].m_pParent = &B[0]; B[0].m_pParent = &A[0]; }; ((void)0, l)(); } // C chain the other way, comma
void n044() { CNodes A; CNodes B; CNodes C; auto l = [&] { C[0].m_pParent = &B[0]; B[0].m_pParent = &A[0]; }; fg_InPlace(l); } // C chain the other way, runner
void n045() { CNodes A; CNodes B; CNodes C; B[0].m_pParent = &C[0]; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); } // C linked, and one linked directly, just called
void n046() { CNodes A; CNodes B; CNodes C; B[0].m_pParent = &C[0]; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); } // C linked, and one linked directly, comma
void n047() { CNodes A; CNodes B; CNodes C; B[0].m_pParent = &C[0]; auto l = [&] { A[0].m_pParent = &B[0]; }; fg_InPlace(l); } // C linked, and one linked directly, runner
void n048() { CNodes A; CNodes B; CNodes C; C[0].m_pParent = &A[0]; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); } // C holder also linked from directly, just called
void n049() { CNodes A; CNodes B; CNodes C; C[0].m_pParent = &A[0]; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); } // C holder also linked from directly, comma
void n050() { CNodes A; CNodes B; CNodes C; C[0].m_pParent = &A[0]; auto l = [&] { A[0].m_pParent = &B[0]; }; fg_InPlace(l); } // C holder also linked from directly, runner
void n051() { CNodes A; CNodes B; CNodePtrs O; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); O.f_Insert(&A[0]); fg_Log(O[0]->m_nCount); } // C an order list by insert, just called
void n052() { CNodes A; CNodes B; CNodePtrs O; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); O.f_Insert(&A[0]); fg_Log(O[0]->m_nCount); } // C an order list by insert, comma
void n053() { CNodes A; CNodes B; CNodePtrs O; auto l = [&] { A[0].m_pParent = &B[0]; }; fg_InPlace(l); O.f_Insert(&A[0]); fg_Log(O[0]->m_nCount); } // C an order list by insert, runner
void n054() { CNodes A; CNodes B; CNodePtrs O; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); O[0] = &A[0]; fg_Log(O[0]->m_nCount); } // C an order list by index, just called
void n055() { CNodes A; CNodes B; CNodePtrs O; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); O[0] = &A[0]; fg_Log(O[0]->m_nCount); } // C an order list by index, comma
void n056() { CNodes A; CNodes B; CNodePtrs O; auto l = [&] { A[0].m_pParent = &B[0]; }; fg_InPlace(l); O[0] = &A[0]; fg_Log(O[0]->m_nCount); } // C an order list by index, runner
void n057() { CNodes A; CNodes B; CNode *O[2] = {}; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); O[0] = &A[0]; fg_Log(O[0]->m_nCount); } // C an array of pointers, just called
void n058() { CNodes A; CNodes B; CNode *O[2] = {}; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); O[0] = &A[0]; fg_Log(O[0]->m_nCount); } // C an array of pointers, comma
void n059() { CNodes A; CNodes B; CNode *O[2] = {}; auto l = [&] { A[0].m_pParent = &B[0]; }; fg_InPlace(l); O[0] = &A[0]; fg_Log(O[0]->m_nCount); } // C an array of pointers, runner
void n060() { CNodes A; CNodes B; CNode N; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); N.m_pParent = &A[0]; } // C a field of a local, just called
void n061() { CNodes A; CNodes B; CNode N; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); N.m_pParent = &A[0]; } // C a field of a local, comma
void n062() { CNodes A; CNodes B; CNode N; auto l = [&] { A[0].m_pParent = &B[0]; }; fg_InPlace(l); N.m_pParent = &A[0]; } // C a field of a local, runner
void n063() { CNodes A; CNodes B; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &A[0]; }; l(); g_Nodes = A; } // W two-way, one goes on, just called
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:91: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n064() { CNodes A; CNodes B; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &A[0]; }; ((void)0, l)(); g_Nodes = A; } // W two-way, one goes on, comma
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:91: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n065() { CNodes A; CNodes B; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &A[0]; }; fg_InPlace(l); g_Nodes = A; } // W two-way, one goes on, runner
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:91: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n066() { CNodes A; CNodes B; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &A[0]; }; l(); g_Nodes = B; } // W two-way, the other goes on, just called
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:91: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n067() { CNodes A; CNodes B; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &A[0]; }; ((void)0, l)(); g_Nodes = B; } // W two-way, the other goes on, comma
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:91: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n068() { CNodes A; CNodes B; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &A[0]; }; fg_InPlace(l); g_Nodes = B; } // W two-way, the other goes on, runner
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:91: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n069() { CNodes A; CNodes B; CNodes C; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &C[0]; }; l(); g_Nodes = A; } // W chain, first goes on, just called
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:101: warning: 'C' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n070() { CNodes A; CNodes B; CNodes C; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &C[0]; }; ((void)0, l)(); g_Nodes = A; } // W chain, first goes on, comma
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:101: warning: 'C' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n071() { CNodes A; CNodes B; CNodes C; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &C[0]; }; fg_InPlace(l); g_Nodes = A; } // W chain, first goes on, runner
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:101: warning: 'C' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n072() { CNodes A; CNodes B; CNodes C; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &C[0]; }; l(); g_Nodes = B; } // W chain, middle goes on, just called
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'C' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n073() { CNodes A; CNodes B; CNodes C; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &C[0]; }; ((void)0, l)(); g_Nodes = B; } // W chain, middle goes on, comma
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'C' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n074() { CNodes A; CNodes B; CNodes C; auto l = [&] { A[0].m_pParent = &B[0]; B[0].m_pParent = &C[0]; }; fg_InPlace(l); g_Nodes = B; } // W chain, middle goes on, runner
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'C' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// What is taken out of one of them, or not.
void n075() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); g_Node = A.f_Extract(0); } // W extracted by value, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n076() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); g_Node = A.f_Extract(0); } // W extracted by value, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n077() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); g_pNode = A.f_Release(0); } // W released pointer kept, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:94: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n078() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); g_pNode = A.f_Release(0); } // W released pointer kept, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:105: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n079() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNode N = A.f_Extract(0); fg_Log(N.m_nCount); } // C extracted, stays, just called
void n080() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNode N = A.f_Extract(0); fg_Log(N.m_nCount); } // C extracted, stays, comma
void n081() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); fg_Fill(A, g_NodesX); } // W filled into a global beside, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n082() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); fg_Fill(A, g_NodesX); } // W filled into a global beside, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n083() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNodesX C; fg_Fill(A, C); fg_Log(C[0].m_nCount); } // C filled into a local beside, just called
void n084() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNodesX C; fg_Fill(A, C); fg_Log(C[0].m_nCount); } // C filled into a local beside, comma
void n085() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNodesX C; fg_Fill(A, C); g_NodesX = C; } // W filled into a local that is copied out, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n086() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNodesX C; fg_Fill(A, C); g_NodesX = C; } // W filled into a local that is copied out, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n087() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); g_NodesX = fg_Made(A); } // W made of it by an undeclared one, kept, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n088() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); g_NodesX = fg_Made(A); } // W made of it by an undeclared one, kept, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n089() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CPairN P{&A[0], &A[1]}; fg_Log(P.m_pA->m_nCount); } // C an aggregate of addresses, just called
void n090() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CPairN P{&A[0], &A[1]}; fg_Log(P.m_pA->m_nCount); } // C an aggregate of addresses, comma
void n091() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CPairN P{&A[0], &A[1]}; g_Node = *P.m_pA; } // W an aggregate copied out, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n092() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CPairN P{&A[0], &A[1]}; g_Node = *P.m_pA; } // W an aggregate copied out, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n093() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNode *O[2] = {&A[0], &A[1]}; fg_Log(O[0]->m_nCount); } // C an array initialised, just called
void n094() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNode *O[2] = {&A[0], &A[1]}; fg_Log(O[0]->m_nCount); } // C an array initialised, comma
void n095() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNode *O[2] = {&A[0], &A[1]}; g_pNode = O[0]; } // W an array initialised, out, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:124: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n096() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNode *O[2] = {&A[0], &A[1]}; g_pNode = O[0]; } // W an array initialised, out, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:135: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n097() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); COrder O(&A[0]); fg_Log(1); } // C made by a constructor that keeps, just called
void n098() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); COrder O(&A[0]); fg_Log(1); } // C made by a constructor that keeps, comma
void n099() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNodePtrs O; O.f_Insert(&A[0]); g_Node = *O[0]; } // W an order list, element read out through it, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:125: warning: 'A' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void n100() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNodePtrs O; O.f_Insert(&A[0]); g_Node = *O[0]; } // W an order list, element read out through it, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:136: warning: 'A' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void n101() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNodePtrs O; O.f_Insert(&A[0]); g_pNode = O[0]; } // W an order list, its pointer out, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:126: warning: 'A' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void n102() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNodePtrs O; O.f_Insert(&A[0]); g_pNode = O[0]; } // W an order list, its pointer out, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:137: warning: 'A' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void n103() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNodePtrs O; O.f_Insert(&A[0]); static CNodePtrs s_O; s_O[0] = O[0]; } // W an order list copied out, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:147: warning: 'A' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void n104() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNodePtrs O; O.f_Insert(&A[0]); static CNodePtrs s_O; s_O[0] = O[0]; } // W an order list copied out, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:158: warning: 'A' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void n105() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); g_pNode = &A[0]; } // W the address into a global, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:94: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n106() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); g_pNode = &A[0]; } // W the address into a global, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:105: warning: 'A' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n107() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); static CNodePtrs s_O; s_O.f_Insert(&A[0]); } // W into a static list, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:119: warning: 'A' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void n108() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); static CNodePtrs s_O; s_O.f_Insert(&A[0]); } // W into a static list, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:130: warning: 'A' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void n109() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNodesX C = A; fg_Log(C[0].m_nCount); } // C local copy of the whole, just called
void n110() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNodesX C = A; fg_Log(C[0].m_nCount); } // C local copy of the whole, comma
void n111() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNodesX C = A; g_NodesX = C; } // W local copy of the whole, out, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n112() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNodesX C = A; g_NodesX = C; } // W local copy of the whole, out, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n113() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNodesX C(A); g_Node = C[0]; } // W local copy, its element out, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n114() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNodesX C(A); g_Node = C[0]; } // W local copy, its element out, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n115() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); A[1].m_pParent = A[0].m_pParent; } // C relinked within, just called
void n116() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); A[1].m_pParent = A[0].m_pParent; } // C relinked within, comma
void n117() { CNodesX D; { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); D[0].m_pParent = A[0].m_pParent; } fg_ReadP(D[0].m_pParent); } // W its pointer into an older one that ends later, just called
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n118() { CNodesX D; { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); D[0].m_pParent = A[0].m_pParent; } fg_ReadP(D[0].m_pParent); } // W its pointer into an older one that ends later, comma
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n119() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); if (CNode *p = A.f_Find(0)) fg_Log(p->m_nCount); } // C found, just called
void n120() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); if (CNode *p = A.f_Find(0)) fg_Log(p->m_nCount); } // C found, comma
void n121() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); if (CNode *p = A.f_Find(0)) g_Node = *p; } // W found, out, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n122() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); if (CNode *p = A.f_Find(0)) g_Node = *p; } // W found, out, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n123() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNodesX C; C[0].m_pParent = &A[0]; fg_Log(C[0].m_nCount); } // C linked from a third, just called
void n124() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNodesX C; C[0].m_pParent = &A[0]; fg_Log(C[0].m_nCount); } // C linked from a third, comma
void n125() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); CNodesX C; C[0].m_pParent = &A[0]; g_NodesX = C; } // W linked from a third that goes on, just called
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n126() { CNodesX A; CNodesX B; auto l = [&] { A[0].m_pParent = &B[0]; }; ((void)0, l)(); CNodesX C; C[0].m_pParent = &A[0]; g_NodesX = C; } // W linked from a third that goes on, comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// The container that a closure's result names, when the closure isn't only called by its name.
void n127() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0]; } // C nothing, comma
void n128() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0]; } // C nothing, tested element
void n129() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_Log(Nodes[0].m_nCount); } // C count field, comma
void n130() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_Log(Nodes[0].m_nCount); } // C count field, tested element
void n131() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_Log(Nodes.f_GetLen()); } // C len, comma
void n132() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_Log(Nodes.f_GetLen()); } // C len, tested element
void n133() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_Log(Nodes[0].f_Count()); } // C const member, comma
void n134() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_Log(Nodes[0].f_Count()); } // C const member, tested element
void n135() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  for (auto &N : Nodes) fg_Log(N.m_nCount); } // C range for, field, comma
void n136() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  for (auto &N : Nodes) fg_Log(N.m_nCount); } // C range for, field, tested element
void n137() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  for (auto &N : Nodes) if (N.m_pParent) fg_Nop(); } // C range for, parent tested, comma
void n138() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes * { return &Nodes; }; auto *p0 = fg_Move(g)(); (*p0)[1].m_pParent = &Roots[0];  for (auto &N : Nodes) if (N.m_pParent) fg_Nop(); } // C range for, parent tested, pointer moved
void n139() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  for (auto &N : Nodes) if (N.m_pParent) fg_Nop(); } // C range for, parent tested, tested element
void n140() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  for (auto &N : Nodes) if (N.m_pParent) fg_Log(N.m_pParent->m_nCount); } // C range for, parent field, comma
void n141() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  for (auto &N : Nodes) if (N.m_pParent) fg_Log(N.m_pParent->m_nCount); } // C range for, parent field, tested element
void n142() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  for (auto &N : Nodes) if (N.m_pParent) ++N.m_pParent->m_nCount; } // C range for, parent changed, comma
void n143() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  for (auto &N : Nodes) if (N.m_pParent) ++N.m_pParent->m_nCount; } // C range for, parent changed, tested element
void n144() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  for (CNode *p = &Nodes[0]; p; p = p->m_pParent) fg_Log(p->m_nCount); } // C walk up, comma
void n145() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  for (CNode *p = &Nodes[0]; p; p = p->m_pParent) fg_Log(p->m_nCount); } // C walk up, tested element
void n146() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_Log(fg_Sum(Nodes)); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): whole by const&, comma
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n147() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_Log(fg_Sum(Nodes)); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): whole by const&, tested element
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n148() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_Log(fg_SumOf(Nodes[0])); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): element by const&, comma
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n149() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_Log(fg_SumOf(Nodes[0])); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): element by const&, tested element
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n150() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_ReadP(&Nodes[0]); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): element by const*, comma
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n151() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_ReadP(&Nodes[0]); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): element by const*, tested element
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n152() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_ReadP(Nodes[0].m_pParent); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): parent by const*, comma
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n153() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_ReadP(Nodes[0].m_pParent); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): parent by const*, tested element
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n154() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_Log(fg_SumOf(*Nodes[0].m_pParent)); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): parent by const&, comma
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n155() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_Log(fg_SumOf(*Nodes[0].m_pParent)); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): parent by const&, tested element
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n156() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_Change(Nodes[0]); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): element by &, comma
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n157() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_Change(Nodes[0]); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): element by &, tested element
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n158() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_Log(Nodes[0].m_pParent->f_Count()); } // C const member of parent, comma
void n159() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_Log(Nodes[0].m_pParent->f_Count()); } // C const member of parent, tested element
void n160() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  Nodes[0].m_pParent->f_Reset(); } // C member of parent, comma
void n161() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  Nodes[0].m_pParent->f_Reset(); } // C member of parent, tested element
void n162() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  Nodes.f_Sort(); } // C sorted, comma
void n163() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  Nodes.f_Sort(); } // C sorted, tested element
void n164() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  Nodes.f_Clear(); } // C cleared, comma
void n165() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  Nodes.f_Clear(); } // C cleared, tested element
void n166() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  auto f2 = [&] { fg_Log(Nodes[0].m_nCount); }; f2(); } // C read in a second closure, comma
void n167() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  auto f2 = [&] { fg_Log(Nodes[0].m_nCount); }; f2(); } // C read in a second closure, tested element
void n168() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  auto f2 = [&] { return Nodes[0].m_pParent->m_nCount; }; fg_Log(f2()); } // C parent read in a second closure, comma
void n169() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  auto f2 = [&] { return Nodes[0].m_pParent->m_nCount; }; fg_Log(f2()); } // C parent read in a second closure, tested element
void n170() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_Log(Nodes[0].m_nCount); return; } // C count returned, comma
void n171() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_Log(Nodes[0].m_nCount); return; } // C count returned, tested element
void n172() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  CNode N = Nodes[0]; fg_Log(N.m_nCount); } // C local copy of element, comma
void n173() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  CNode N = Nodes[0]; fg_Log(N.m_nCount); } // C local copy of element, tested element
void n174() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  CNodes Other = Nodes; fg_Log(Other.f_GetLen()); } // C local copy of whole, comma
void n175() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  CNodes Other = Nodes; fg_Log(Other.f_GetLen()); } // C local copy of whole, tested element
void n176() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  CNode *p = Nodes[0].m_pParent; fg_Log(p->m_nCount); } // C parent in local, comma
void n177() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  CNode *p = Nodes[0].m_pParent; fg_Log(p->m_nCount); } // C parent in local, tested element
void n178() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  if (Nodes[0].m_pParent == &Roots[1]) fg_Nop(); } // C compared, comma
void n179() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  if (Nodes[0].m_pParent == &Roots[1]) fg_Nop(); } // C compared, tested element
void n180() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  Nodes[0].m_pParent = nullptr; } // C reset, comma
void n181() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  Nodes[0].m_pParent = nullptr; } // C reset, tested element
void n182() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_InPlace([&] { fg_Log(Nodes[0].m_nCount); }); } // C in a runner, comma
void n183() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_InPlace([&] { fg_Log(Nodes[0].m_nCount); }); } // C in a runner, tested element
void n184() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  fg_InPlace([&] { fg_Log(Nodes[0].m_pParent->m_nCount); }); } // C parent in a runner, comma
void n185() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  fg_InPlace([&] { fg_Log(Nodes[0].m_pParent->m_nCount); }); } // C parent in a runner, tested element
void n186() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0]; } // C goes out before, refilled, comma
void n187() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0]; } // C goes out before, refilled, tested element
void n188() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0];  for (auto &N : Nodes) if (N.m_pParent) fg_Log(N.m_pParent->m_nCount); } // C siblings, comma
void n189() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0];  for (auto &N : Nodes) if (N.m_pParent) fg_Log(N.m_pParent->m_nCount); } // C siblings, tested element
void n190() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0]; g_Nodes = Nodes; } // W copied out, comma
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n191() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0]; g_Nodes = Nodes; } // W copied out, tested element
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n192() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0]; CNodes C = Nodes; g_Nodes = C; } // W a local copy out, comma
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n193() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0]; CNodes C = Nodes; g_Nodes = C; } // W a local copy out, tested element
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n194() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0]; g_pNode = &Nodes[0]; } // W its address out, comma
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:153: warning: 'Nodes' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n195() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0]; g_pNode = &Nodes[0]; } // W its address out, tested element
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:163: warning: 'Nodes' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n196() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0]; CNodePtrs O; O.f_Insert(&Nodes[1]); g_Node = *O[0]; } // W read out through an order list, comma
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:188: warning: 'Nodes' ends with its scope, but what is kept here refers to it (given to a parameter declared {{.*}}
void n197() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0]; CNodePtrs O; O.f_Insert(&Nodes[1]); g_Node = *O[0]; } // W read out through an order list, tested element
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:198: warning: 'Nodes' ends with its scope, but what is kept here refers to it (given to a parameter declared {{.*}}
void n198() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0]; CNodes C; C[0].m_pParent = &Nodes[1]; g_Nodes = C; } // W linked from one that goes on, comma
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n199() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0]; CNodes C; C[0].m_pParent = &Nodes[1]; g_Nodes = C; } // W linked from one that goes on, tested element
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n200() { CNodes Nodes; CNodes Roots; auto g = [&]() -> CNodes & { return Nodes; }; auto &r = ((void)0, g)(); r[1].m_pParent = &Roots[0]; auto r2 = [&]() -> CNodes & { return Nodes; }; auto &q = r2(); g_Nodes = q; } // W out by another result, comma
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n201() { CNodes Nodes; CNodes Roots; auto g = [&](int i) -> CNode & { return Nodes[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &Roots[0]; auto r2 = [&]() -> CNodes & { return Nodes; }; auto &q = r2(); g_Nodes = q; } // W out by another result, tested element
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'Roots' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
// The five ways out, of such a result.
void n202() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap & { return Builds; }; auto &R = Rules[0]; auto &B = ((void)0, l1)()[0]; B.m_pParent = &R; } // C ref-result, comma, nothing
void n203() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap & { return Builds; }; auto &R = Rules[0]; auto &B = ((void)0, l1)()[0]; B.m_pParent = &R; g_Map = Builds; } // W ref-result, comma, toglobal
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
CElemMap n204() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap & { return Builds; }; auto &R = Rules[0]; auto &B = ((void)0, l1)()[0]; B.m_pParent = &R; return Builds; } // W ref-result, comma, returned
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n205() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap & { return Builds; }; auto &R = Rules[0]; auto &B = ((void)0, l1)()[0]; B.m_pParent = &R; fg_KeepsMap(Builds); } // W ref-result, comma, kept
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n206() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap & { return Builds; }; auto &R = Rules[0]; auto &B = ((void)0, l1)()[0]; B.m_pParent = &R; g_pEl = Builds[0].m_pParent; } // W ref-result, comma, elementout
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n207() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap & { return Builds; }; auto &R = Rules[0]; auto &B = ((void)0, l1)()[0]; B.m_pParent = &R; g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W ref-result, comma, leaves
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n208() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap & { return Builds; }; if (&l1 != nullptr) fg_Nop(); auto &r = l1(); auto &R = Rules[0]; auto &B = r[0]; B.m_pParent = &R; } // C ref-result, tested, nothing
void n209() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap & { return Builds; }; if (&l1 != nullptr) fg_Nop(); auto &r = l1(); auto &R = Rules[0]; auto &B = r[0]; B.m_pParent = &R; g_Map = Builds; } // W ref-result, tested, toglobal
// CHECK-MESSAGES: :[[@LINE-1]]:194: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
CElemMap n210() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap & { return Builds; }; if (&l1 != nullptr) fg_Nop(); auto &r = l1(); auto &R = Rules[0]; auto &B = r[0]; B.m_pParent = &R; return Builds; } // W ref-result, tested, returned
// CHECK-MESSAGES: :[[@LINE-1]]:198: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n211() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap & { return Builds; }; if (&l1 != nullptr) fg_Nop(); auto &r = l1(); auto &R = Rules[0]; auto &B = r[0]; B.m_pParent = &R; fg_KeepsMap(Builds); } // W ref-result, tested, kept
// CHECK-MESSAGES: :[[@LINE-1]]:194: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n212() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap & { return Builds; }; if (&l1 != nullptr) fg_Nop(); auto &r = l1(); auto &R = Rules[0]; auto &B = r[0]; B.m_pParent = &R; g_pEl = Builds[0].m_pParent; } // W ref-result, tested, elementout
// CHECK-MESSAGES: :[[@LINE-1]]:194: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n213() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap & { return Builds; }; if (&l1 != nullptr) fg_Nop(); auto &r = l1(); auto &R = Rules[0]; auto &B = r[0]; B.m_pParent = &R; g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W ref-result, tested, leaves
// CHECK-MESSAGES: :[[@LINE-1]]:194: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n214() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap * { return &Builds; }; auto &R = Rules[0]; auto &B = (*((void)0, l1)())[0]; B.m_pParent = &R; } // C pointer-result, comma, nothing
void n215() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap * { return &Builds; }; auto &R = Rules[0]; auto &B = (*((void)0, l1)())[0]; B.m_pParent = &R; g_Map = Builds; } // W pointer-result, comma, toglobal
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
CElemMap n216() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap * { return &Builds; }; auto &R = Rules[0]; auto &B = (*((void)0, l1)())[0]; B.m_pParent = &R; return Builds; } // W pointer-result, comma, returned
// CHECK-MESSAGES: :[[@LINE-1]]:170: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n217() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap * { return &Builds; }; auto &R = Rules[0]; auto &B = (*((void)0, l1)())[0]; B.m_pParent = &R; fg_KeepsMap(Builds); } // W pointer-result, comma, kept
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n218() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap * { return &Builds; }; auto &R = Rules[0]; auto &B = (*((void)0, l1)())[0]; B.m_pParent = &R; g_pEl = Builds[0].m_pParent; } // W pointer-result, comma, elementout
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n219() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElemMap * { return &Builds; }; auto &R = Rules[0]; auto &B = (*((void)0, l1)())[0]; B.m_pParent = &R; g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W pointer-result, comma, leaves
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n220() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElem & { return Builds[0]; }; auto &B = ((void)0, l1)(); B.m_pParent = &Rules[0]; } // C element-result, comma, nothing
void n221() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElem & { return Builds[0]; }; auto &B = ((void)0, l1)(); B.m_pParent = &Rules[0]; g_Map = Builds; } // W element-result, comma, toglobal
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
CElemMap n222() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElem & { return Builds[0]; }; auto &B = ((void)0, l1)(); B.m_pParent = &Rules[0]; return Builds; } // W element-result, comma, returned
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n223() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElem & { return Builds[0]; }; auto &B = ((void)0, l1)(); B.m_pParent = &Rules[0]; fg_KeepsMap(Builds); } // W element-result, comma, kept
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n224() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElem & { return Builds[0]; }; auto &B = ((void)0, l1)(); B.m_pParent = &Rules[0]; g_pEl = Builds[0].m_pParent; } // W element-result, comma, elementout
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
void n225() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() -> CElem & { return Builds[0]; }; auto &B = ((void)0, l1)(); B.m_pParent = &Rules[0]; g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W element-result, comma, leaves
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'Rules' ends with its scope, but what a call gives back of it by its declaration (a parameter d{{.*}}
// The caller's container isn't asked.
void n226(CNodes *_pN) { auto &W = *_pN; auto k = [&](auto &&_g) -> decltype(auto) { return _g(); }; auto l = [&]() -> CNodes & { return W; }; auto &r = k(l); CNode *p = nullptr; for (int i = 0; i < 3; ++i) { auto &G = r[i]; G.m_pParent = p; p = &G; } } // C elements of what a parameter points to, by a result
