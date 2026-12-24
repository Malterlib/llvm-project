// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// The way from a closure's result to the place that is stored to, by the kinds of expressions it goes through: where one isn't followed, the
// result leaves. W is a defect, C is right.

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
void fg_UndN(CNodesS &_n); void fg_UndB(CNodesS &_n) { g_NS = _n; } void fg_UndCB(CNodesS const &_n) { g_NS = _n; } void fg_UndR(CNodesS &_n) { _n.f_Find(0)->m_nCount = 1; } int fg_SumS(CNodesS const &_n); void fg_UndP(CNodesS *_p) { g_NS = *_p; } void fg_ChangeS(CNodeS &_n); struct CTaker { void f_Take(CNodesS &_n); void f_Read(CNodesS const &_n) const; };
CNodesS &fg_SameD(DMibReturnsPart() CNodesS &_n); int fg_SumD(DMibNotGivenBack CNodesS const &_n);
void *operator new(__SIZE_TYPE__, void *_p) noexcept; void *operator new[](__SIZE_TYPE__, void *_p) noexcept; struct CRefS { CNodeS &m_r; }; struct CRefN { CNodeS &m_r; int m_n; };
struct CTakes { CTakes(CNodesS const &_n); int m_n; }; struct CTakesD { CTakesD(DMibNotGivenBack CNodesS const &_n); int m_n; }; void fg_Converts(CTakes _t); bool operator == (CNodesS const &_a, CNodesS const &_b); struct CSame { int m_n; bool operator == (CSame const &) const = default; };
// By each kind of expression: an object that is made there, a member that is named by a pointer, what a way can not be followed through.
void n001() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr{{&((void)0, l)()[0], nullptr}}.m_a[0]->m_pParent = &R[0]; g_NS = H; } // W temporary
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n002() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto q = &CNodeS::m_pParent; ((void)0, l)()[0].*q = &R[0]; g_NS = H; } // W member pointer
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n003() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto q = &CNodeS::m_pParent; (&((void)0, l)()[0])->*q = &R[0]; g_NS = H; } // W member pointer by ->*
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n004() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0]}; auto q = &CNodeS::m_pParent; a[0]->*q = &R[0]; g_NS = H; } // W member pointer from an array
// CHECK-MESSAGES: :[[@LINE-1]]:168: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n005() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ({ auto *p = &((void)0, l)()[0]; p; })->m_pParent = &R[0]; g_NS = H; } // W statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n006() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((CNodeS *)(unsigned long)&((void)0, l)()[0])->m_pParent = &R[0]; g_NS = H; } // W through a number
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n007() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; unsigned long n = (unsigned long)&((void)0, l)()[0]; ((CNodeS *)n)->m_pParent = &R[0]; g_NS = H; } // W through a number variable
// CHECK-MESSAGES: :[[@LINE-1]]:171: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n008() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (new CArr{{&((void)0, l)()[0], nullptr}})->m_a[0]->m_pParent = &R[0]; g_NS = H; } // W new object
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'H' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:154: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n009() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr &&r = CArr{{&((void)0, l)()[0], nullptr}}; r.m_a[0]->m_pParent = &R[0]; g_NS = H; } // W temporary by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:161: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n010() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr const &r = CArr{{&((void)0, l)()[0], nullptr}}; r.m_a[0]->m_pParent = &R[0]; g_NS = H; } // W temporary to const reference
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n011() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (fg_B() ? CArr{{&((void)0, l)()[0], nullptr}} : CArr{}).m_a[0]->m_pParent = &R[0]; g_NS = H; } // W conditional of temporaries
// CHECK-MESSAGES: :[[@LINE-1]]:167: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n012() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr{.m_a = {&((void)0, l)()[0], nullptr}}.m_a[0]->m_pParent = &R[0]; g_NS = H; } // W designated
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n013() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((CArr){{&((void)0, l)()[0], nullptr}}).m_a[0]->m_pParent = &R[0]; g_NS = H; } // W compound literal
// CHECK-MESSAGES: :[[@LINE-1]]:151: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n014() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; using CAr = CNodeS *[2]; CAr{&((void)0, l)()[0], nullptr}[0]->m_pParent = &R[0]; g_NS = H; } // W array literal
// CHECK-MESSAGES: :[[@LINE-1]]:165: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n015() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *p{&((void)0, l)()[0]}; p->m_pParent = &R[0]; g_NS = H; } // W braces
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n016() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0]}; CNodeS **p{a}; p[0]->m_pParent = &R[0]; g_NS = H; } // W pointer to pointer in braces
// CHECK-MESSAGES: :[[@LINE-1]]:161: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n017() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *n = nullptr; (n ?: &((void)0, l)()[0])->m_pParent = &R[0]; g_NS = H; } // W binary conditional
// CHECK-MESSAGES: :[[@LINE-1]]:151: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n018() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *n; (n = &((void)0, l)()[0])->m_pParent = &R[0]; g_NS = H; } // W assignment result
// CHECK-MESSAGES: :[[@LINE-1]]:140: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n019() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *n = &((void)0, l)()[0]; (++n)->m_pParent = &R[0]; g_NS = H; } // W increment
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n020() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; __builtin_launder(&((void)0, l)()[0])->m_pParent = &R[0]; g_NS = H; } // W launder
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n021() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; __builtin_choose_expr(1, &((void)0, l)()[0], nullptr)->m_pParent = &R[0]; g_NS = H; } // W choose
// CHECK-MESSAGES: :[[@LINE-1]]:158: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n022() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; _Generic(1, int: &((void)0, l)()[0], default: nullptr)->m_pParent = &R[0]; g_NS = H; } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n023() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; __builtin_bit_cast(CNodeS *, &((void)0, l)()[0])->m_pParent = &R[0]; g_NS = H; } // W bit cast
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n024() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw{&((void)0, l)()[0]}.m_p->m_pParent = &R[0]; g_NS = H; } // W init list object
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n025() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw(&((void)0, l)()[0]).m_p->m_pParent = &R[0]; g_NS = H; } // W aggregate parens
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n026() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr v = CArr{{&((void)0, l)()[0], nullptr}}; v.m_a[0]->m_pParent = &R[0]; g_NS = H; } // W copy of a temporary held
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n027() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; g_NS = H; } // W plain
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n028() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; fg_Pt(((void)0, l)()[0])->m_pParent = &R[0]; g_NS = H; } // W part function
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n029() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr{{&((void)0, l)()[0], nullptr}}.m_a[0]->m_pParent = &R[0];  } // known, right but reported: temporary, stays
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n030() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto q = &CNodeS::m_pParent; ((void)0, l)()[0].*q = &R[0];  } // known, right but reported: member pointer, stays
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n031() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto q = &CNodeS::m_pParent; (&((void)0, l)()[0])->*q = &R[0];  } // known, right but reported: member pointer by ->*, stays
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n032() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0]}; auto q = &CNodeS::m_pParent; a[0]->*q = &R[0];  } // known, right but reported: member pointer from an array, stays
// CHECK-MESSAGES: :[[@LINE-1]]:168: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n033() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ({ auto *p = &((void)0, l)()[0]; p; })->m_pParent = &R[0];  } // known, right but reported: statement expression, stays
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n034() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((CNodeS *)(unsigned long)&((void)0, l)()[0])->m_pParent = &R[0];  } // known, right but reported: through a number, stays
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n035() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; unsigned long n = (unsigned long)&((void)0, l)()[0]; ((CNodeS *)n)->m_pParent = &R[0];  } // known, right but reported: through a number variable, stays
// CHECK-MESSAGES: :[[@LINE-1]]:171: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n036() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (new CArr{{&((void)0, l)()[0], nullptr}})->m_a[0]->m_pParent = &R[0];  } // known, right but reported: new object, stays
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'H' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:154: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n037() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr &&r = CArr{{&((void)0, l)()[0], nullptr}}; r.m_a[0]->m_pParent = &R[0];  } // known, right but reported: temporary by a reference, stays
// CHECK-MESSAGES: :[[@LINE-1]]:161: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n038() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr const &r = CArr{{&((void)0, l)()[0], nullptr}}; r.m_a[0]->m_pParent = &R[0];  } // known, right but reported: temporary to const reference, stays
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n039() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (fg_B() ? CArr{{&((void)0, l)()[0], nullptr}} : CArr{}).m_a[0]->m_pParent = &R[0];  } // known, right but reported: conditional of temporaries, stays
// CHECK-MESSAGES: :[[@LINE-1]]:167: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n040() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr{.m_a = {&((void)0, l)()[0], nullptr}}.m_a[0]->m_pParent = &R[0];  } // known, right but reported: designated, stays
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n041() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((CArr){{&((void)0, l)()[0], nullptr}}).m_a[0]->m_pParent = &R[0];  } // known, right but reported: compound literal, stays
// CHECK-MESSAGES: :[[@LINE-1]]:151: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n042() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; using CAr = CNodeS *[2]; CAr{&((void)0, l)()[0], nullptr}[0]->m_pParent = &R[0];  } // known, right but reported: array literal, stays
// CHECK-MESSAGES: :[[@LINE-1]]:165: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n043() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *p{&((void)0, l)()[0]}; p->m_pParent = &R[0];  } // known, right but reported: braces, stays
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n044() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {&((void)0, l)()[0]}; CNodeS **p{a}; p[0]->m_pParent = &R[0];  } // known, right but reported: pointer to pointer in braces, stays
// CHECK-MESSAGES: :[[@LINE-1]]:161: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n045() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *n = nullptr; (n ?: &((void)0, l)()[0])->m_pParent = &R[0];  } // known, right but reported: binary conditional, stays
// CHECK-MESSAGES: :[[@LINE-1]]:151: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n046() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *n; (n = &((void)0, l)()[0])->m_pParent = &R[0];  } // known, right but reported: assignment result, stays
// CHECK-MESSAGES: :[[@LINE-1]]:140: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n047() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *n = &((void)0, l)()[0]; (++n)->m_pParent = &R[0];  } // C increment, stays
void n048() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; __builtin_launder(&((void)0, l)()[0])->m_pParent = &R[0];  } // known, right but reported: launder, stays
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n049() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; __builtin_choose_expr(1, &((void)0, l)()[0], nullptr)->m_pParent = &R[0];  } // known, right but reported: choose, stays
// CHECK-MESSAGES: :[[@LINE-1]]:158: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n050() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; _Generic(1, int: &((void)0, l)()[0], default: nullptr)->m_pParent = &R[0];  } // known, right but reported: generic, stays
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n051() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; __builtin_bit_cast(CNodeS *, &((void)0, l)()[0])->m_pParent = &R[0];  } // known, right but reported: bit cast, stays
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n052() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw{&((void)0, l)()[0]}.m_p->m_pParent = &R[0];  } // known, right but reported: init list object, stays
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n053() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CVw(&((void)0, l)()[0]).m_p->m_pParent = &R[0];  } // known, right but reported: aggregate parens, stays
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n054() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CArr v = CArr{{&((void)0, l)()[0], nullptr}}; v.m_a[0]->m_pParent = &R[0];  } // C copy of a temporary held, stays
void n055() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0];  } // C plain, stays
void n056() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; fg_Pt(((void)0, l)()[0])->m_pParent = &R[0];  } // C part function, stays
void n057() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {{&((void)0, l)()[0]}, nullptr}; a[0]->m_pParent = &R[0]; g_NS = H; } // W braces in an array
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n058() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS &r{((void)0, l)()[0]}; r.m_pParent = &R[0]; g_NS = H; } // W braces, reference
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n059() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *p{}; p = {&((void)0, l)()[0]}; p->m_pParent = &R[0]; g_NS = H; } // W braces later
// CHECK-MESSAGES: :[[@LINE-1]]:145: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n060() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_a[1] = &R[0]; g_NS = H; } // W member array
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n061() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_In.m_p = &R[0]; g_NS = H; } // W nested member
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n062() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; ((void)0, l)()[0].m_pParent += 1; g_NS = H; } // W compound step
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n063() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if ((((void)0, l)()[0].m_pParent = &R[0])) fg_Nop(); g_NS = H; } // W structured store in a condition
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n064() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto k = [&]() -> CNodesS & { return ((void)0, l)(); }; k()[0].m_pParent = &R[0]; g_NS = H; } // W through two results
// CHECK-MESSAGES: :[[@LINE-1]]:166: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n065() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; [&]() -> CNodeS & { return ((void)0, l)()[0]; }().m_pParent = &R[0]; g_NS = H; } // W lambda in place
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n066() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto pf = &CNodesS::f_Find; (((void)0, l)().*pf)(0)->m_pParent = &R[0]; g_NS = H; } // W member function pointer
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'f_Find' is declared DMibReturnsPart, which its callers rely on, but it is converted here to wh{{.*}}
void n067() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS **q = &((void)0, l)()[0].m_pParent; *q = &R[0]; g_NS = H; } // W address of a member
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n068() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; const_cast<CNodeS *volatile &>(((void)0, l)()[0].m_pParent) = &R[0]; g_NS = H; } // W volatile cast
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n069() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; *reinterpret_cast<void **>(&((void)0, l)()[0].m_pParent) = &R[0]; g_NS = H; } // W reinterpret
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n070() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (fg_B() ? ((void)0, l)()[0] : O[0]).m_pParent = &R[0]; g_NS = H; } // W ternary of places
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n071() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (auto *p = &((void)0, l)()[0]) p->m_pParent = &R[0]; g_NS = H; } // W switch init
// CHECK-MESSAGES: :[[@LINE-1]]:140: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n072() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; for (auto *p = &((void)0, l)()[0]; p; p = nullptr) p->m_pParent = &R[0]; g_NS = H; } // W for init
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n073() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *p = nullptr; for (int i = 0; i < 2; ++i) { if (p) p->m_pParent = &R[0]; p = &((void)0, l)()[0]; } g_NS = H; } // W goto-less loop
// CHECK-MESSAGES: :[[@LINE-1]]:164: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n074() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto s = [&](CNodeS *p = nullptr) { p->m_pParent = &R[0]; }; s(&((void)0, l)()[0]); g_NS = H; } // W default argument
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n075() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto s = [&](auto &&p) { p->m_pParent = &R[0]; }; s(&((void)0, l)()[0]); g_NS = H; } // W generic closure
// CHECK-MESSAGES: :[[@LINE-1]]:131: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n076() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto s = [&](auto *...p) { ((p->m_pParent = &R[0]), ...); }; s(&((void)0, l)()[0]); g_NS = H; } // W variadic closure
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n077() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto &&m = fg_Move(((void)0, l)()[0]); m.m_pParent = &R[0]; g_NS = H; } // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n078() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *a[2] = {{&((void)0, l)()[0]}, nullptr}; a[0]->m_pParent = &R[0];  } // known, right but reported: braces in an array, stays
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n079() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS &r{((void)0, l)()[0]}; r.m_pParent = &R[0];  } // known, right but reported: braces, reference, stays
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n080() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *p{}; p = {&((void)0, l)()[0]}; p->m_pParent = &R[0];  } // known, right but reported: braces later, stays
// CHECK-MESSAGES: :[[@LINE-1]]:145: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n081() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_a[1] = &R[0];  } // C member array, stays
void n082() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_In.m_p = &R[0];  } // C nested member, stays
void n083() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; ((void)0, l)()[0].m_pParent += 1;  } // C compound step, stays
void n084() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if ((((void)0, l)()[0].m_pParent = &R[0])) fg_Nop();  } // C structured store in a condition, stays
void n085() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto k = [&]() -> CNodesS & { return ((void)0, l)(); }; k()[0].m_pParent = &R[0];  } // C through two results, stays
void n086() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; [&]() -> CNodeS & { return ((void)0, l)()[0]; }().m_pParent = &R[0];  } // C lambda in place, stays
void n087() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto pf = &CNodesS::f_Find; (((void)0, l)().*pf)(0)->m_pParent = &R[0];  } // known, right but reported: member function pointer, stays
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'f_Find' is declared DMibReturnsPart, which its callers rely on, but it is converted here to wh{{.*}}
void n088() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS **q = &((void)0, l)()[0].m_pParent; *q = &R[0];  } // C address of a member, stays
void n089() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; const_cast<CNodeS *volatile &>(((void)0, l)()[0].m_pParent) = &R[0];  } // C volatile cast, stays
void n090() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; *reinterpret_cast<void **>(&((void)0, l)()[0].m_pParent) = &R[0];  } // C reinterpret, stays
void n091() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; (fg_B() ? ((void)0, l)()[0] : O[0]).m_pParent = &R[0];  } // C ternary of places, stays
void n092() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; if (auto *p = &((void)0, l)()[0]) p->m_pParent = &R[0];  } // C switch init, stays
void n093() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; for (auto *p = &((void)0, l)()[0]; p; p = nullptr) p->m_pParent = &R[0];  } // C for init, stays
void n094() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; CNodeS *p = nullptr; for (int i = 0; i < 2; ++i) { if (p) p->m_pParent = &R[0]; p = &((void)0, l)()[0]; }  } // C goto-less loop, stays
void n095() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto s = [&](CNodeS *p = nullptr) { p->m_pParent = &R[0]; }; s(&((void)0, l)()[0]);  } // C default argument, stays
void n096() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto s = [&](auto &&p) { p->m_pParent = &R[0]; }; s(&((void)0, l)()[0]);  } // known, right but reported: generic closure, stays
// CHECK-MESSAGES: :[[@LINE-1]]:131: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n097() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto s = [&](auto *...p) { ((p->m_pParent = &R[0]), ...); }; s(&((void)0, l)()[0]);  } // C variadic closure, stays
void n098() { CNodesS H; CNodesS R; CNodesS O; auto l = [&]() -> CNodesS & { return H; }; auto &&m = fg_Move(((void)0, l)()[0]); m.m_pParent = &R[0];  } // C moved, stays
void n099() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; fg_UndN(H); } // W given to a function that declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n100() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; fg_UndB(H); } // W whose body copies it
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n101() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; fg_UndCB(H); } // W to const, whose body copies it
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n102() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; fg_UndP(&H); } // W its address, whose body copies it
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n103() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; fg_InPlace([&] { fg_UndB(H); }); } // W in a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n104() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; CTaker T; T.f_Take(H); } // W to a member function
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n105() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; fg_UndR(H); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): given to a function that declares nothing: whose body only changes a number
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n106() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; (void)fg_SumS(H); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): given to a function that declares nothing: to const, without a body
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n107() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; fg_ChangeS(H[0]); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): given to a function that declares nothing: an element, without a body
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n108() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; CTaker T; T.f_Read(H); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): given to a function that declares nothing: to const, to a member function
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n109() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; (void)fg_SumD(H); } // C given to one that declares it, not given back
void n110() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; (void)fg_SameD(H); } // C declared to give it back, stays
void n111() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; g_NS = fg_SameD(H); } // W declared to give it back, then out
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n112() { CNodesS H; CNodesS R; auto g = [&]() -> CNodesS * { return &H; }; auto *p = fg_Move(g)(); (*p)[1].m_pParent = &R[0]; (void)fg_SumS(H); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): given to a function that declares nothing: the closure moved
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n113() { CNodesS H; CNodesS R; auto g = [&](int i) -> CNodeS & { return H[i]; }; if (&g != nullptr) fg_Nop(); g(1).m_pParent = &R[0]; fg_ChangeS(H[0]); } // known, right but reported (a word on the parameter ends it, DMibNotGivenBack): given to a function that declares nothing: the closure tested
// CHECK-MESSAGES: :[[@LINE-1]]:133: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n114() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; new (&((void)0, l)()[0].m_pParent) CNodeS *(&R[0]); g_NS = H; } // W made by new at the place
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n115() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; new (&((void)0, l)()[0]) CNodeS{&R[0]}; g_NS = H; } // W an element made by new
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n116() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; new (&((void)0, l)()[0].m_In) CNodeS::CIn{&R[0]}; g_NS = H; } // W an inner object made by new
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n117() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; new (&((void)0, l)()[0].m_a) (CNodeS *[2]){&R[0], nullptr}; g_NS = H; } // W an array made by new
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n118() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; auto **f = &((void)0, l)()[0].m_pParent; new (f) CNodeS *(&R[0]); g_NS = H; } // W made by new where a pointer leads
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n119() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; new (fg_B() ? &((void)0, l)()[0].m_pParent : &R[1].m_pParent) CNodeS *(&R[0]); g_NS = H; } // W made by new in one of two places
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n120() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CRefS v{((void)0, l)()[0]}; auto &[r] = v; r.m_pParent = &R[0]; g_NS = H; } // W a binding to a reference member
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n121() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CRefN v{((void)0, l)()[0], 1}; auto [r, n] = v; r.m_pParent = &R[0]; g_NS = H; } // W the same by copy
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n122() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CRefS v{((void)0, l)()[0]}; auto &[r] = v; new (&r.m_pParent) CNodeS *(&R[0]); g_NS = H; } // W and made by new there
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n123() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; CTakes T(H); (void)T; } // W given to a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n124() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; new CTakes(H); } // W to one by new
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n125() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; fg_Converts(H); } // W to one by a conversion
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n126() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; (void)(H == R); } // W to an operator that is written
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n127() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; ((void)0, l)()[0].m_pParent = &R[0]; CTakesD T(H); (void)T; } // C to a constructor that declares it
void n128() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; new (&((void)0, l)()[0].m_pParent) CNodeS *(nullptr); g_NS = H; } // C null made by new
void n129() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; (void)&((void)0, l)()[0]; alignas(CNodeS) char b[sizeof(CNodeS)]; auto *p = new (b) CNodeS{&R[0]}; (void)p->m_nCount; } // C an object of its own storage
void n130() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; new (&((void)0, l)()[0].m_pParent) CNodeS *(&R[0]); } // known, right but reported: made by new at the place, stays
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void n131() { CNodesS H; CNodesS R; auto l = [&]() -> CNodesS & { return H; }; CRefS v{((void)0, l)()[0]}; auto &[r] = v; r.m_pParent = &R[0]; } // known, right but reported: a binding to a reference member, stays
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'R' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
