// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=TLNEW %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// The same, the option set in the options file instead of the check options.
// RUN: cp %S/Inputs/ClangTidyOptions.yaml %t.kept.yaml && printf 'malterlib-actor-phase.KeptConstParameters: true\n' >> %t.kept.yaml
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%t.kept.yaml'}}" -- -I %S/Inputs

// Assignment 43 item 3 (side branch constref; SOLVER.md "Side branch: locals given by reference to const"): a
// proven local given to a callee, then used at the sink of each value rule (DMibStaticStorage, DMibActorEntriesOf,
// DMibReturnsPart, DMibReturnsThreadLocal). The old engine keeps a local bound to a parameter proven unless the call
// keeps it beyond itself (keptBeyondCall: DMibKeepsArgument, or a visible body that keeps it) or its result, a
// reference or a pointer, is kept; the new engine doesn't count a const view of the local bound to a reference
// parameter for the call alone (CInstruction::LentOperands; CONTRACTS.md §1.C.2 row 8 (f)): not declared to keep
// it, no body here, a result that can't refer to it. W: the old engine reports; C: it doesn't. Where the new engine
// still reports a C (a visible body, a constructor declared to keep it, a result that can refer to it, a
// conditional), the cell says so.
// With malterlib-actor-phase's option KeptConstParameters (Assignment 91 item 3, design B; KEPT): the local is lent by the
// callee's declaration, a body or not, and what the callee keeps is reported in the callee; a const it takes away is
// malterlib-cast-away-const's (CAST).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CD { int m_Value = 0; };
inline CD g_D;
inline CD g_D2;
void fg_Need(DMibStaticStorage CD *_p);
struct CEntry { int m_Value = 0; };
namespace NP { template <typename T> struct TCPool { T *f_GetFirst() { return fg_ModelResult<T *>(*this); } }; }
struct CPlain { int m_Value; int m_Other; };
thread_local CPlain t_X;
namespace N_static
{
using T = CD;
void fg_Other();
T *fg_Unknown();
// by reference to const, unseen bodies
void fg_UCR(T *const &_r);
void fg_KCR(DMibKeepsArgument T *const &_r);
void fg_UCCR(T const *const &_r);
void fg_UCP(T *const *_pp);
void fg_KCP(DMibKeepsArgument T *const *_pp);
void fg_UR(T *&_r);
void fg_UP(T **_pp);
void fg_URR(T *&&_r);
void fg_UV(T *_p);
// a view class holding a reference
struct CView { T *const &m_r; };
void fg_UView(CView _v);
struct CViewC { CViewC(T *const &_r); T *const *m_p; };
void fg_UViewC(CViewC _v);
// visible bodies
inline void fg_VisNo(T *const &_r) { (void)_r; }
inline T *const *g_ppKept = nullptr;
inline void fg_VisKeep(T *const &_r) { g_ppKept = &_r; }
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:51: warning: '_r' is given by reference to const, which callers trust not{{.*}}
inline void fg_VisPass(T *const &_r) { fg_UCR(_r); }
inline void fg_VisPassK(T *const &_r) { fg_KCR(_r); }
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:48: warning: '_r' is given by reference to const, which callers trust not{{.*}}
// constructors
struct CC { CC(T *const &_r); CC(DMibKeepsArgument T *const &_r, int); };
// operators
struct CO { void operator()(T *const &_r) const; void operator[](T *const &_r) const; };
inline CO g_O;
struct CW {};
void operator<<(CW, T *const &_r);
// variadics
void fg_Var(int, ...);
template <typename... t_CArgs> void fg_VarT(t_CArgs const &... _Args);
template <typename... t_CArgs> void fg_VarK(DMibKeepsArgument t_CArgs const &... _Args);
// coroutines and callees whose result can hold the reference
NMib::NConcurrency::TCFuture<void> fg_Co(T *const &_r);
NMib::NConcurrency::TCFuture<void> fg_CoK(DMibKeepsArgument T *const &_r);
inline NMib::NConcurrency::TCFuture<int> fg_CoVis(T *const &_r) { fg_Other(); co_return 0; }
T *const &fg_Ret(T *const &_r);
T *const *fg_RetP(T *const &_r);
struct CHolds { T *const &m_r; };
CHolds fg_Wrap(T *const &_r);
// a class-typed local
struct CBox { T *m_p; void f_Read() const; void f_Write(); void f_ReadK(this CBox const &Self); void f_ReadKK(DMibKeepsArgument this CBox const &Self); };
// a const helper (a reference to const of its argument), unseen
template <typename t_CType> t_CType const &fg_Const(t_CType &_Value);
void fS_none() { CD *p = &g_D;  fg_Other(); fg_Need(p); } // C
void fS_ucr() { CD *p = &g_D; fg_UCR(p); fg_Other(); fg_Need(p); } // C
void fS_kcr() { CD *p = &g_D; fg_KCR(p); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:38: warning: 'p' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:62: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:62: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_uccr_conv() { CD *p = &g_D; fg_UCCR(p); fg_Other(); fg_Need(p); } // C
void fS_ucp() { CD *p = &g_D; fg_UCP(&p); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:63: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:63: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_ur() { CD *p = &g_D; fg_UR(p); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:60: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:60: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_uv() { CD *p = &g_D; fg_UV(p); fg_Other(); fg_Need(p); } // C
void fS_view_aggregate() { CD *p = &g_D; fg_UView(CView{p}); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:82: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_view_ctor() { CD *p = &g_D; fg_UViewC(CViewC(p)); fg_Other(); fg_Need(p); } // C (new: taken, the object constructed can hold it)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:79: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:79: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_vis_no() { CD *p = &g_D; fg_VisNo(p); fg_Other(); fg_Need(p); } // C (new: taken, a body here)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:67: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_vis_keep() { CD *p = &g_D; fg_VisKeep(p); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:71: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_vis_passk() { CD *p = &g_D; fg_VisPassK(p); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:73: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_ctor() { CD *p = &g_D; CC c(p); fg_Other(); fg_Need(p); } // C
void fS_ctor_k() { CD *p = &g_D; CC c(p, 0); fg_Other(); fg_Need(p); } // C (new: taken, declared to keep it; the old engine ignores the declaration on a constructor)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:66: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_op_call() { CD *p = &g_D; g_O(p); fg_Other(); fg_Need(p); } // C
void fS_op_free() { CD *p = &g_D; CW{} << p; fg_Other(); fg_Need(p); } // C
void fS_var_t() { CD *p = &g_D; fg_VarT(p); fg_Other(); fg_Need(p); } // C
void fS_var_tk() { CD *p = &g_D; fg_VarK(p); fg_Other(); fg_Need(p); } // W (KEPT: C, a parameter of a template's type keeps only a copy of p's value, Assignment 92 (e))
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_co() { CD *p = &g_D; fg_Co(p); fg_Other(); fg_Need(p); } // C
void fS_co_k() { CD *p = &g_D; fg_CoK(p); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:39: warning: 'p' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:63: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:63: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_ret_dropped() { CD *p = &g_D; fg_Ret(p); fg_Other(); fg_Need(p); } // C (new: taken, its result can refer to it)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:70: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:70: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_ret_bound() { CD *p = &g_D; T *const &r = fg_Ret(p); (void)r; fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:91: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_wrap() { CD *p = &g_D; CHolds h = fg_Wrap(p); (void)h; fg_Other(); fg_Need(p); } // C (new: taken, its result can hold it)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:84: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_reset_good() { CD *p = &g_D; fg_UCR(p); p = &g_D2; fg_Other(); fg_Need(p); } // C
void fS_loop() { CD *p = &g_D; for (int i = 0; i < 3; ++i) fg_UCR(p); fg_Other(); fg_Need(p); } // C
void fS_two() { CD *p = &g_D; fg_UCR(p); fg_UCR(p); fg_Other(); fg_Need(p); } // C
void fS_named_ref() { CD *p = &g_D; T *const &r = p; fg_UCR(r); fg_Other(); fg_Need(p); } // C
void fS_named_ref_k() { CD *p = &g_D; T *const &r = p; fg_KCR(r); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:63: warning: 'p' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:87: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:87: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_const_helper() { CD *p = &g_D; fg_UCR(fg_Const(p)); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:81: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:81: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_lambda_inplace() { CD *p = &g_D; [&] { fg_UCR(p); }(); fg_Other(); fg_Need(p); } // C
void fS_lambda_init_inplace() { CD *p = &g_D; [&r = fg_Const(p)] { fg_UCR(r); }(); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:104: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:104: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_lambda_leaving() { CD *p = &g_D; auto fL = [&] { fg_UCR(p); }; fg_Other(); fL(); fg_Other(); fg_Need(p); } // C
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:110: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:110: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void fS_static_cast_const() { CD *p = &g_D; fg_UCR(static_cast<T *const &>(p)); fg_Other(); fg_Need(p); } // C
void fS_cond() { CD *p = &g_D; fg_UCR(true ? p : p); fg_Other(); fg_Need(p); } // C (new: its address taken by the conditional)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:74: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:74: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_W_ucr_bad() { CD *p = &g_D; fg_UCR(p); p = fg_Unknown(); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:86: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:86: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_W_loop_bad() { CD *p = &g_D; for (int i = 0; i < 3; ++i) { fg_UCR(p); p = fg_Unknown(); } fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:119: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:119: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fS_W_named_ref_bad() { CD *p = &g_D; T *const &r = p; fg_UCR(r); p = fg_Unknown(); fg_Other(); fg_Need(p); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:109: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:109: warning: '_p' is declared to point to what has static storage duratio{{.*}}
}
namespace N_part
{
using T = int;
void fg_Other();
T *fg_Unknown();
// by reference to const, unseen bodies
void fg_UCR(T *const &_r);
void fg_KCR(DMibKeepsArgument T *const &_r);
void fg_UCCR(T const *const &_r);
void fg_UCP(T *const *_pp);
void fg_KCP(DMibKeepsArgument T *const *_pp);
void fg_UR(T *&_r);
void fg_UP(T **_pp);
void fg_URR(T *&&_r);
void fg_UV(T *_p);
// a view class holding a reference
struct CView { T *const &m_r; };
void fg_UView(CView _v);
struct CViewC { CViewC(T *const &_r); T *const *m_p; };
void fg_UViewC(CViewC _v);
// visible bodies
inline void fg_VisNo(T *const &_r) { (void)_r; }
inline T *const *g_ppKept = nullptr;
inline void fg_VisKeep(T *const &_r) { g_ppKept = &_r; }
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:51: warning: '_r' is given by reference to const, which callers trust not{{.*}}
inline void fg_VisPass(T *const &_r) { fg_UCR(_r); }
inline void fg_VisPassK(T *const &_r) { fg_KCR(_r); }
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:48: warning: '_r' is given by reference to const, which callers trust not{{.*}}
// constructors
struct CC { CC(T *const &_r); CC(DMibKeepsArgument T *const &_r, int); };
// operators
struct CO { void operator()(T *const &_r) const; void operator[](T *const &_r) const; };
inline CO g_O;
struct CW {};
void operator<<(CW, T *const &_r);
// variadics
void fg_Var(int, ...);
template <typename... t_CArgs> void fg_VarT(t_CArgs const &... _Args);
template <typename... t_CArgs> void fg_VarK(DMibKeepsArgument t_CArgs const &... _Args);
// coroutines and callees whose result can hold the reference
NMib::NConcurrency::TCFuture<void> fg_Co(T *const &_r);
NMib::NConcurrency::TCFuture<void> fg_CoK(DMibKeepsArgument T *const &_r);
inline NMib::NConcurrency::TCFuture<int> fg_CoVis(T *const &_r) { fg_Other(); co_return 0; }
T *const &fg_Ret(T *const &_r);
T *const *fg_RetP(T *const &_r);
struct CHolds { T *const &m_r; };
CHolds fg_Wrap(T *const &_r);
// a class-typed local
struct CBox { T *m_p; void f_Read() const; void f_Write(); void f_ReadK(this CBox const &Self); void f_ReadKK(DMibKeepsArgument this CBox const &Self); };
// a const helper (a reference to const of its argument), unseen
template <typename t_CType> t_CType const &fg_Const(t_CType &_Value);
int *fP_none(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value;  fg_Other(); return p; } // C
int *fP_ucr(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UCR(p); fg_Other(); return p; } // C
int *fP_kcr(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_KCR(p); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:75: warning: 'p' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:98: warning: 'fP_kcr' is declared to return a part of what it is given (D{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:98: warning: 'fP_kcr' is declared to return a part of what it is given (D{{.*}}
int *fP_uccr_conv(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UCCR(p); fg_Other(); return p; } // C
int *fP_ucp(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UCP(&p); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:99: warning: 'fP_ucp' is declared to return a part of what it is given (D{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:99: warning: 'fP_ucp' is declared to return a part of what it is given (D{{.*}}
int *fP_ur(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UR(p); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:96: warning: 'fP_ur' is declared to return a part of what it is given (DM{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:96: warning: 'fP_ur' is declared to return a part of what it is given (DM{{.*}}
int *fP_uv(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UV(p); fg_Other(); return p; } // C
int *fP_view_aggregate(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UView(CView{p}); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:118: warning: 'fP_view_aggregate' is declared to return a part of what it {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:118: warning: 'fP_view_aggregate' is declared to return a part of what it {{.*}}
int *fP_view_ctor(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UViewC(CViewC(p)); fg_Other(); return p; } // C (new: taken, the object constructed can hold it)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:115: warning: 'fP_view_ctor' is declared to return a part of what it is gi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:115: warning: 'fP_view_ctor' is declared to return a part of what it is gi{{.*}}
int *fP_vis_no(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_VisNo(p); fg_Other(); return p; } // C (new: taken, a body here)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:103: warning: 'fP_vis_no' is declared to return a part of what it is given{{.*}}
int *fP_vis_keep(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_VisKeep(p); fg_Other(); return p; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:107: warning: 'fP_vis_keep' is declared to return a part of what it is giv{{.*}}
int *fP_vis_passk(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_VisPassK(p); fg_Other(); return p; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:109: warning: 'fP_vis_passk' is declared to return a part of what it is gi{{.*}}
int *fP_ctor(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; CC c(p); fg_Other(); return p; } // C
int *fP_ctor_k(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; CC c(p, 0); fg_Other(); return p; } // C (new: taken, declared to keep it; the old engine ignores the declaration on a constructor)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:102: warning: 'fP_ctor_k' is declared to return a part of what it is given{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:102: warning: 'fP_ctor_k' is declared to return a part of what it is given{{.*}}
int *fP_op_call(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; g_O(p); fg_Other(); return p; } // C
int *fP_op_free(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; CW{} << p; fg_Other(); return p; } // C
int *fP_var_t(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_VarT(p); fg_Other(); return p; } // C
int *fP_var_tk(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_VarK(p); fg_Other(); return p; } // W (KEPT: C, Assignment 92 (e))
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:102: warning: 'fP_var_tk' is declared to return a part of what it is given{{.*}}
int *fP_co(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_Co(p); fg_Other(); return p; } // C
int *fP_co_k(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_CoK(p); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:76: warning: 'p' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:99: warning: 'fP_co_k' is declared to return a part of what it is given ({{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:99: warning: 'fP_co_k' is declared to return a part of what it is given ({{.*}}
int *fP_ret_dropped(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_Ret(p); fg_Other(); return p; } // C (new: taken, its result can refer to it)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:106: warning: 'fP_ret_dropped' is declared to return a part of what it is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:106: warning: 'fP_ret_dropped' is declared to return a part of what it is {{.*}}
int *fP_ret_bound(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; T *const &r = fg_Ret(p); (void)r; fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:127: warning: 'fP_ret_bound' is declared to return a part of what it is gi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:127: warning: 'fP_ret_bound' is declared to return a part of what it is gi{{.*}}
int *fP_wrap(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; CHolds h = fg_Wrap(p); (void)h; fg_Other(); return p; } // C (new: taken, its result can hold it)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:120: warning: 'fP_wrap' is declared to return a part of what it is given ({{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:120: warning: 'fP_wrap' is declared to return a part of what it is given ({{.*}}
int *fP_reset_good(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UCR(p); p = &_p->m_Other; fg_Other(); return p; } // C
int *fP_loop(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; for (int i = 0; i < 3; ++i) fg_UCR(p); fg_Other(); return p; } // C
int *fP_two(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UCR(p); fg_UCR(p); fg_Other(); return p; } // C
int *fP_named_ref(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; T *const &r = p; fg_UCR(r); fg_Other(); return p; } // C
int *fP_named_ref_k(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; T *const &r = p; fg_KCR(r); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:100: warning: 'p' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:123: warning: 'fP_named_ref_k' is declared to return a part of what it is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:123: warning: 'fP_named_ref_k' is declared to return a part of what it is {{.*}}
int *fP_const_helper(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UCR(fg_Const(p)); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:117: warning: 'fP_const_helper' is declared to return a part of what it is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:117: warning: 'fP_const_helper' is declared to return a part of what it is{{.*}}
int *fP_lambda_inplace(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; [&] { fg_UCR(p); }(); fg_Other(); return p; } // C
int *fP_lambda_init_inplace(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; [&r = fg_Const(p)] { fg_UCR(r); }(); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:140: warning: 'fP_lambda_init_inplace' is declared to return a part of wha{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:140: warning: 'fP_lambda_init_inplace' is declared to return a part of wha{{.*}}
int *fP_lambda_leaving(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; auto fL = [&] { fg_UCR(p); }; fg_Other(); fL(); fg_Other(); return p; } // C
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:146: warning: 'fP_lambda_leaving' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only nul{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:146: warning: 'fP_lambda_leaving' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only nul{{.*}}
int *fP_static_cast_const(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UCR(static_cast<T *const &>(p)); fg_Other(); return p; } // C
int *fP_cond(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UCR(true ? p : p); fg_Other(); return p; } // C (new: its address taken by the conditional)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:110: warning: 'fP_cond' is declared to return a part of what it is given ({{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:110: warning: 'fP_cond' is declared to return a part of what it is given ({{.*}}
int *fP_W_ucr_bad(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; fg_UCR(p); p = fg_Unknown(); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:122: warning: 'fP_W_ucr_bad' is declared to return a part of what it is gi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:122: warning: 'fP_W_ucr_bad' is declared to return a part of what it is gi{{.*}}
int *fP_W_loop_bad(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; for (int i = 0; i < 3; ++i) { fg_UCR(p); p = fg_Unknown(); } fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:155: warning: 'fP_W_loop_bad' is declared to return a part of what it is g{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:155: warning: 'fP_W_loop_bad' is declared to return a part of what it is g{{.*}}
int *fP_W_named_ref_bad(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; T *const &r = p; fg_UCR(r); p = fg_Unknown(); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:145: warning: 'fP_W_named_ref_bad' is declared to return a part of what it{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:145: warning: 'fP_W_named_ref_bad' is declared to return a part of what it{{.*}}
}
namespace N_tl
{
using T = CPlain;
void fg_Other();
T *fg_Unknown();
// by reference to const, unseen bodies
void fg_UCR(T *const &_r);
void fg_KCR(DMibKeepsArgument T *const &_r);
void fg_UCCR(T const *const &_r);
void fg_UCP(T *const *_pp);
void fg_KCP(DMibKeepsArgument T *const *_pp);
void fg_UR(T *&_r);
void fg_UP(T **_pp);
void fg_URR(T *&&_r);
void fg_UV(T *_p);
// a view class holding a reference
struct CView { T *const &m_r; };
void fg_UView(CView _v);
struct CViewC { CViewC(T *const &_r); T *const *m_p; };
void fg_UViewC(CViewC _v);
// visible bodies
inline void fg_VisNo(T *const &_r) { (void)_r; }
inline T *const *g_ppKept = nullptr;
inline void fg_VisKeep(T *const &_r) { g_ppKept = &_r; }
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:51: warning: '_r' is given by reference to const, which callers trust not{{.*}}
inline void fg_VisPass(T *const &_r) { fg_UCR(_r); }
inline void fg_VisPassK(T *const &_r) { fg_KCR(_r); }
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:48: warning: '_r' is given by reference to const, which callers trust not{{.*}}
// constructors
struct CC { CC(T *const &_r); CC(DMibKeepsArgument T *const &_r, int); };
// operators
struct CO { void operator()(T *const &_r) const; void operator[](T *const &_r) const; };
inline CO g_O;
struct CW {};
void operator<<(CW, T *const &_r);
// variadics
void fg_Var(int, ...);
template <typename... t_CArgs> void fg_VarT(t_CArgs const &... _Args);
template <typename... t_CArgs> void fg_VarK(DMibKeepsArgument t_CArgs const &... _Args);
// coroutines and callees whose result can hold the reference
NMib::NConcurrency::TCFuture<void> fg_Co(T *const &_r);
NMib::NConcurrency::TCFuture<void> fg_CoK(DMibKeepsArgument T *const &_r);
inline NMib::NConcurrency::TCFuture<int> fg_CoVis(T *const &_r) { fg_Other(); co_return 0; }
T *const &fg_Ret(T *const &_r);
T *const *fg_RetP(T *const &_r);
struct CHolds { T *const &m_r; };
CHolds fg_Wrap(T *const &_r);
// a class-typed local
struct CBox { T *m_p; void f_Read() const; void f_Write(); void f_ReadK(this CBox const &Self); void f_ReadKK(DMibKeepsArgument this CBox const &Self); };
// a const helper (a reference to const of its argument), unseen
template <typename t_CType> t_CType const &fg_Const(t_CType &_Value);
DMibReturnsThreadLocal CPlain *fT_none() { CPlain *p = &t_X;  fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_ucr() { CPlain *p = &t_X; fg_UCR(p); fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_kcr() { CPlain *p = &t_X; fg_KCR(p); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:68: warning: 'p' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-TLNEW: :[[@LINE-2]]:91: warning: 'fT_kcr' is declared to return thread-local data of the thre{{.*}}
DMibReturnsThreadLocal CPlain *fT_uccr_conv() { CPlain *p = &t_X; fg_UCCR(p); fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_ucp() { CPlain *p = &t_X; fg_UCP(&p); fg_Other(); return p; } // W
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:92: warning: 'fT_ucp' is declared to return thread-local data of the thre{{.*}}
DMibReturnsThreadLocal CPlain *fT_ur() { CPlain *p = &t_X; fg_UR(p); fg_Other(); return p; } // W
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:89: warning: 'fT_ur' is declared to return thread-local data of the threa{{.*}}
DMibReturnsThreadLocal CPlain *fT_uv() { CPlain *p = &t_X; fg_UV(p); fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_view_aggregate() { CPlain *p = &t_X; fg_UView(CView{p}); fg_Other(); return p; } // W
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:111: warning: 'fT_view_aggregate' is declared to return thread-local data {{.*}}
DMibReturnsThreadLocal CPlain *fT_view_ctor() { CPlain *p = &t_X; fg_UViewC(CViewC(p)); fg_Other(); return p; } // C (new: taken, the object constructed can hold it)
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:108: warning: 'fT_view_ctor' is declared to return thread-local data of th{{.*}}
DMibReturnsThreadLocal CPlain *fT_vis_no() { CPlain *p = &t_X; fg_VisNo(p); fg_Other(); return p; } // C (new: taken, a body here)
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:96: warning: 'fT_vis_no' is declared to return thread-local data of the t{{.*}}
DMibReturnsThreadLocal CPlain *fT_vis_keep() { CPlain *p = &t_X; fg_VisKeep(p); fg_Other(); return p; } // W
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:100: warning: 'fT_vis_keep' is declared to return thread-local data of the{{.*}}
DMibReturnsThreadLocal CPlain *fT_vis_passk() { CPlain *p = &t_X; fg_VisPassK(p); fg_Other(); return p; } // W
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:102: warning: 'fT_vis_passk' is declared to return thread-local data of th{{.*}}
DMibReturnsThreadLocal CPlain *fT_ctor() { CPlain *p = &t_X; CC c(p); fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_ctor_k() { CPlain *p = &t_X; CC c(p, 0); fg_Other(); return p; } // C (new: taken, declared to keep it; the old engine ignores the declaration on a constructor)
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:95: warning: 'fT_ctor_k' is declared to return thread-local data of the t{{.*}}
DMibReturnsThreadLocal CPlain *fT_op_call() { CPlain *p = &t_X; g_O(p); fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_op_free() { CPlain *p = &t_X; CW{} << p; fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_var_t() { CPlain *p = &t_X; fg_VarT(p); fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_var_tk() { CPlain *p = &t_X; fg_VarK(p); fg_Other(); return p; } // W
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:95: warning: 'fT_var_tk' is declared to return thread-local data of the t{{.*}}
DMibReturnsThreadLocal CPlain *fT_co() { CPlain *p = &t_X; fg_Co(p); fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_co_k() { CPlain *p = &t_X; fg_CoK(p); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:69: warning: 'p' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-TLNEW: :[[@LINE-2]]:92: warning: 'fT_co_k' is declared to return thread-local data of the thr{{.*}}
DMibReturnsThreadLocal CPlain *fT_ret_dropped() { CPlain *p = &t_X; fg_Ret(p); fg_Other(); return p; } // C (new: taken, its result can refer to it)
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:99: warning: 'fT_ret_dropped' is declared to return thread-local data of {{.*}}
DMibReturnsThreadLocal CPlain *fT_ret_bound() { CPlain *p = &t_X; T *const &r = fg_Ret(p); (void)r; fg_Other(); return p; } // W
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:120: warning: 'fT_ret_bound' is declared to return thread-local data of th{{.*}}
DMibReturnsThreadLocal CPlain *fT_wrap() { CPlain *p = &t_X; CHolds h = fg_Wrap(p); (void)h; fg_Other(); return p; } // C (new: taken, its result can hold it)
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:113: warning: 'fT_wrap' is declared to return thread-local data of the thr{{.*}}
DMibReturnsThreadLocal CPlain *fT_reset_good() { CPlain *p = &t_X; fg_UCR(p); p = &t_X; fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_loop() { CPlain *p = &t_X; for (int i = 0; i < 3; ++i) fg_UCR(p); fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_two() { CPlain *p = &t_X; fg_UCR(p); fg_UCR(p); fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_named_ref() { CPlain *p = &t_X; T *const &r = p; fg_UCR(r); fg_Other(); return p; } // C (new: reported, list D's reaching rule leaves out a local bound to a reference or used in a lambda)
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:114: warning: 'fT_named_ref' is declared to return thread-local data of th{{.*}}
DMibReturnsThreadLocal CPlain *fT_named_ref_k() { CPlain *p = &t_X; T *const &r = p; fg_KCR(r); fg_Other(); return p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:93: warning: 'p' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-TLNEW: :[[@LINE-2]]:116: warning: 'fT_named_ref_k' is declared to return thread-local data of {{.*}}
DMibReturnsThreadLocal CPlain *fT_const_helper() { CPlain *p = &t_X; fg_UCR(fg_Const(p)); fg_Other(); return p; } // W
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:110: warning: 'fT_const_helper' is declared to return thread-local data of{{.*}}
DMibReturnsThreadLocal CPlain *fT_lambda_inplace() { CPlain *p = &t_X; [&] { fg_UCR(p); }(); fg_Other(); return p; } // C (new: reported, list D's reaching rule leaves out a local bound to a reference or used in a lambda)
DMibReturnsThreadLocal CPlain *fT_lambda_init_inplace() { CPlain *p = &t_X; [&r = fg_Const(p)] { fg_UCR(r); }(); fg_Other(); return p; } // W
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:133: warning: 'fT_lambda_init_inplace' is declared to return thread-local {{.*}}
DMibReturnsThreadLocal CPlain *fT_lambda_leaving() { CPlain *p = &t_X; auto fL = [&] { fg_UCR(p); }; fg_Other(); fL(); fg_Other(); return p; } // C
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:139: warning: 'fT_lambda_leaving' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), but what it returns here m{{.*}}
DMibReturnsThreadLocal CPlain *fT_static_cast_const() { CPlain *p = &t_X; fg_UCR(static_cast<T *const &>(p)); fg_Other(); return p; } // C
DMibReturnsThreadLocal CPlain *fT_cond() { CPlain *p = &t_X; fg_UCR(true ? p : p); fg_Other(); return p; } // C (new: its address taken by the conditional)
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:103: warning: 'fT_cond' is declared to return thread-local data of the thr{{.*}}
DMibReturnsThreadLocal CPlain *fT_W_ucr_bad() { CPlain *p = &t_X; fg_UCR(p); p = fg_Unknown(); fg_Other(); return p; } // W
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:115: warning: 'fT_W_ucr_bad' is declared to return thread-local data of th{{.*}}
DMibReturnsThreadLocal CPlain *fT_W_loop_bad() { CPlain *p = &t_X; for (int i = 0; i < 3; ++i) { fg_UCR(p); p = fg_Unknown(); } fg_Other(); return p; } // W
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:148: warning: 'fT_W_loop_bad' is declared to return thread-local data of t{{.*}}
DMibReturnsThreadLocal CPlain *fT_W_named_ref_bad() { CPlain *p = &t_X; T *const &r = p; fg_UCR(r); p = fg_Unknown(); fg_Other(); return p; } // W
// CHECK-MESSAGES-TLNEW: :[[@LINE-1]]:138: warning: 'fT_W_named_ref_bad' is declared to return thread-local data{{.*}}
}
namespace N_entries
{
using T = CEntry;
void fg_Other();
T *fg_Unknown();
// by reference to const, unseen bodies
void fg_UCR(T *const &_r);
void fg_KCR(DMibKeepsArgument T *const &_r);
void fg_UCCR(T const *const &_r);
void fg_UCP(T *const *_pp);
void fg_KCP(DMibKeepsArgument T *const *_pp);
void fg_UR(T *&_r);
void fg_UP(T **_pp);
void fg_URR(T *&&_r);
void fg_UV(T *_p);
// a view class holding a reference
struct CView { T *const &m_r; };
void fg_UView(CView _v);
struct CViewC { CViewC(T *const &_r); T *const *m_p; };
void fg_UViewC(CViewC _v);
// visible bodies
inline void fg_VisNo(T *const &_r) { (void)_r; }
inline T *const *g_ppKept = nullptr;
inline void fg_VisKeep(T *const &_r) { g_ppKept = &_r; }
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:51: warning: '_r' is given by reference to const, which callers trust not{{.*}}
inline void fg_VisPass(T *const &_r) { fg_UCR(_r); }
inline void fg_VisPassK(T *const &_r) { fg_KCR(_r); }
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:48: warning: '_r' is given by reference to const, which callers trust not{{.*}}
// constructors
struct CC { CC(T *const &_r); CC(DMibKeepsArgument T *const &_r, int); };
// operators
struct CO { void operator()(T *const &_r) const; void operator[](T *const &_r) const; };
inline CO g_O;
struct CW {};
void operator<<(CW, T *const &_r);
// variadics
void fg_Var(int, ...);
template <typename... t_CArgs> void fg_VarT(t_CArgs const &... _Args);
template <typename... t_CArgs> void fg_VarK(DMibKeepsArgument t_CArgs const &... _Args);
// coroutines and callees whose result can hold the reference
NMib::NConcurrency::TCFuture<void> fg_Co(T *const &_r);
NMib::NConcurrency::TCFuture<void> fg_CoK(DMibKeepsArgument T *const &_r);
inline NMib::NConcurrency::TCFuture<int> fg_CoVis(T *const &_r) { fg_Other(); co_return 0; }
T *const &fg_Ret(T *const &_r);
T *const *fg_RetP(T *const &_r);
struct CHolds { T *const &m_r; };
CHolds fg_Wrap(T *const &_r);
// a class-typed local
struct CBox { T *m_p; void f_Read() const; void f_Write(); void f_ReadK(this CBox const &Self); void f_ReadKK(DMibKeepsArgument this CBox const &Self); };
// a const helper (a reference to const of its argument), unseen
template <typename t_CType> t_CType const &fg_Const(t_CType &_Value);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	void fE_none() { CEntry *p = mp_Pool.f_GetFirst();  fg_Other(); mp_pCur = p; } // C
	void fE_ucr() { CEntry *p = mp_Pool.f_GetFirst(); fg_UCR(p); fg_Other(); mp_pCur = p; } // C
	void fE_kcr() { CEntry *p = mp_Pool.f_GetFirst(); fg_KCR(p); fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:59: warning: 'p' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:85: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:85: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_uccr_conv() { CEntry *p = mp_Pool.f_GetFirst(); fg_UCCR(p); fg_Other(); mp_pCur = p; } // C
	void fE_ucp() { CEntry *p = mp_Pool.f_GetFirst(); fg_UCP(&p); fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:86: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:86: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_ur() { CEntry *p = mp_Pool.f_GetFirst(); fg_UR(p); fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:83: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:83: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_uv() { CEntry *p = mp_Pool.f_GetFirst(); fg_UV(p); fg_Other(); mp_pCur = p; } // C
	void fE_view_aggregate() { CEntry *p = mp_Pool.f_GetFirst(); fg_UView(CView{p}); fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:105: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:105: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_view_ctor() { CEntry *p = mp_Pool.f_GetFirst(); fg_UViewC(CViewC(p)); fg_Other(); mp_pCur = p; } // C (new: taken, the object constructed can hold it)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:102: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:102: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_vis_no() { CEntry *p = mp_Pool.f_GetFirst(); fg_VisNo(p); fg_Other(); mp_pCur = p; } // C (new: taken, a body here)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:90: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_vis_keep() { CEntry *p = mp_Pool.f_GetFirst(); fg_VisKeep(p); fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:94: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_vis_passk() { CEntry *p = mp_Pool.f_GetFirst(); fg_VisPassK(p); fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:96: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_ctor() { CEntry *p = mp_Pool.f_GetFirst(); CC c(p); fg_Other(); mp_pCur = p; } // C
	void fE_ctor_k() { CEntry *p = mp_Pool.f_GetFirst(); CC c(p, 0); fg_Other(); mp_pCur = p; } // C (new: taken, declared to keep it; the old engine ignores the declaration on a constructor)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:89: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:89: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_op_call() { CEntry *p = mp_Pool.f_GetFirst(); g_O(p); fg_Other(); mp_pCur = p; } // C
	void fE_op_free() { CEntry *p = mp_Pool.f_GetFirst(); CW{} << p; fg_Other(); mp_pCur = p; } // C
	void fE_var_t() { CEntry *p = mp_Pool.f_GetFirst(); fg_VarT(p); fg_Other(); mp_pCur = p; } // C
	void fE_var_tk() { CEntry *p = mp_Pool.f_GetFirst(); fg_VarK(p); fg_Other(); mp_pCur = p; } // W (KEPT: C, Assignment 92 (e))
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:89: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_co() { CEntry *p = mp_Pool.f_GetFirst(); fg_Co(p); fg_Other(); mp_pCur = p; } // C
	void fE_co_k() { CEntry *p = mp_Pool.f_GetFirst(); fg_CoK(p); fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:60: warning: 'p' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:86: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:86: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_ret_dropped() { CEntry *p = mp_Pool.f_GetFirst(); fg_Ret(p); fg_Other(); mp_pCur = p; } // C (new: taken, its result can refer to it)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:93: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:93: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_ret_bound() { CEntry *p = mp_Pool.f_GetFirst(); T *const &r = fg_Ret(p); (void)r; fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:114: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:114: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_wrap() { CEntry *p = mp_Pool.f_GetFirst(); CHolds h = fg_Wrap(p); (void)h; fg_Other(); mp_pCur = p; } // C (new: taken, its result can hold it)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:107: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:107: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_reset_good() { CEntry *p = mp_Pool.f_GetFirst(); fg_UCR(p); p = mp_Pool.f_GetFirst(); fg_Other(); mp_pCur = p; } // C
	void fE_loop() { CEntry *p = mp_Pool.f_GetFirst(); for (int i = 0; i < 3; ++i) fg_UCR(p); fg_Other(); mp_pCur = p; } // C
	void fE_two() { CEntry *p = mp_Pool.f_GetFirst(); fg_UCR(p); fg_UCR(p); fg_Other(); mp_pCur = p; } // C
	void fE_named_ref() { CEntry *p = mp_Pool.f_GetFirst(); T *const &r = p; fg_UCR(r); fg_Other(); mp_pCur = p; } // C
	void fE_named_ref_k() { CEntry *p = mp_Pool.f_GetFirst(); T *const &r = p; fg_KCR(r); fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:84: warning: 'p' ends with its scope, but what is kept here refers to it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:110: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:110: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_const_helper() { CEntry *p = mp_Pool.f_GetFirst(); fg_UCR(fg_Const(p)); fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:104: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:104: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_lambda_inplace() { CEntry *p = mp_Pool.f_GetFirst(); [&] { fg_UCR(p); }(); fg_Other(); mp_pCur = p; } // C
	void fE_lambda_init_inplace() { CEntry *p = mp_Pool.f_GetFirst(); [&r = fg_Const(p)] { fg_UCR(r); }(); fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:127: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:127: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_lambda_leaving() { CEntry *p = mp_Pool.f_GetFirst(); auto fL = [&] { fg_UCR(p); }; fg_Other(); fL(); fg_Other(); mp_pCur = p; } // C (as fS_lambda_leaving: the value rules' closed list in every function, X1)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:133: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an e{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:133: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an e{{.*}}
	void fE_static_cast_const() { CEntry *p = mp_Pool.f_GetFirst(); fg_UCR(static_cast<T *const &>(p)); fg_Other(); mp_pCur = p; } // C
	void fE_cond() { CEntry *p = mp_Pool.f_GetFirst(); fg_UCR(true ? p : p); fg_Other(); mp_pCur = p; } // C (new: its address taken by the conditional)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:97: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:97: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_W_ucr_bad() { CEntry *p = mp_Pool.f_GetFirst(); fg_UCR(p); p = fg_Unknown(); fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:109: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:109: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_W_loop_bad() { CEntry *p = mp_Pool.f_GetFirst(); for (int i = 0; i < 3; ++i) { fg_UCR(p); p = fg_Unknown(); } fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:142: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:142: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	void fE_W_named_ref_bad() { CEntry *p = mp_Pool.f_GetFirst(); T *const &r = p; fg_UCR(r); p = fg_Unknown(); fg_Other(); mp_pCur = p; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:132: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:132: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
};
}
