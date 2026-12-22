// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A copy of a holder made before it is given anything holds nothing of it only where the copy is known to share nothing with it. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
template <typename T> struct TCUniquePointer { TCUniquePointer(); TCUniquePointer(TCUniquePointer &&); TCUniquePointer &operator = (TCUniquePointer &&); ~TCUniquePointer(); T *m_p; };
struct CFo2 { CFo2(); template <typename F2> CFo2(F2 &_f) : m_p(&_f) {} void *m_p; }; struct CState { CFo m_f; }; struct CStB { int m_n; }; struct CStD : CStB { CFo m_f; }; template <typename T> struct TCVec { TCVec(); T *m_pData; int m_n; }; struct CNodeSh { TCUniquePointer<CNodeSh> m_pNext; TCSharedPointer<CState> m_p; }; struct CInc;
struct CVoid { void *m_p; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CVoid g_CVoid;
struct CBaseP { CStB *m_p; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CBaseP g_CBaseP;
struct CPP { CState **m_pp; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CPP g_CPP;
struct CConstP { CState const *m_p; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CConstP g_CConstP;
struct CVecP { TCVec<CState *> m_v; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CVecP g_CVecP;
struct CVecS { TCVec<CState> m_v; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CVecS g_CVecS;
struct CNodeU { CNodeSh *m_p; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CNodeU g_CNodeU;
struct CArrP { CState *m_a[2]; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CArrP g_CArrP;
struct CAnon { struct { CState *m_p; }; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CAnon g_CAnon;
struct CUni { union { CState *m_p; int m_n; }; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CUni g_CUni;
struct CInl { CState m_s; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CInl g_CInl;
struct CNum { int m_n; CFo2 m_f; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CNum g_CNum;
struct CStrS { CStr m_s; int m_n; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CStrS g_CStrS;
struct CWk { TCWeakPointer<CState> m_p; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CWk g_CWk;
struct CCharP { char const *m_p; CFo2 m_f; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CCharP g_CCharP;
struct CIncP { struct CInc *m_p; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CIncP g_CIncP;
struct CFnP { void (*m_pf)(); CFo2 m_f; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CFnP g_CFnP;
struct CRefM { CState &m_r; void f_Insert(DMibKeepsArgument CFo &&_f); }; struct CWr { CState *m_p; CWr(); CWr(CWr const &); CWr &operator = (CWr const &); void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CWr g_CWr; struct CHasF { TCFunction<void ()> m_f; void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CHasF g_CHasF; inline CRefM *g_pRefM; struct CDerSh : CNodeSh { void f_Insert(DMibKeepsArgument CFo &&_f); }; inline CDerSh g_CDerSh; inline CFo g_f3;
void s01() { CD L; CVoid C; g_CVoid = C; INS; } // W a type-erased state
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s02() { CD L; CBaseP C; g_CBaseP = C; INS; } // W a base of the state
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s03() { CD L; CPP C; g_CPP = C; INS; } // W a pointer to a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s04() { CD L; CConstP C; g_CConstP = C; INS; } // W to const
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s05() { CD L; CVecP C; g_CVecP = C; INS; } // W a container of pointers
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s06() { CD L; CVecS C; g_CVecS = C; INS; } // W a container the compiler copies: both have one block
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s07() { CD L; CNodeU C; g_CNodeU = C; INS; } // W a pointer to a node with a shared owner
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s08() { CD L; CArrP C; g_CArrP = C; INS; } // W an array of pointers
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s09() { CD L; CAnon C; g_CAnon = C; INS; } // W an anonymous struct
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s10() { CD L; CUni C; g_CUni = C; INS; } // W a union
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s11() { CD L; CInl C; g_CInl = C; INS; } // W a written copy in it
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s12() { CD L; CNum C; g_CNum = C; INS; } // W a pointer to anything in it: shared (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s13() { CD L; CStrS C; g_CStrS = C; INS; } // W known false until 7.2.1g: a string
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void s14() { CD L; CWk C; g_CWk = C; INS; } // W a weak owner
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s15() { CD L; CCharP C; g_CCharP = C; INS; } // W a pointer to anything in it: shared (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s16() { CD L; CIncP C; g_CIncP = C; INS; } // W only named
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s17() { CD L; CFnP C; g_CFnP = C; INS; } // W a pointer to anything in it: shared (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r01(CState &_s) { CD L; CRefM C{_s}; g_pRefM = new CRefM(C); INS; } // W a reference member
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:67: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r02() { CD L; CWr C; g_CWr = C; INS; } // W a written copy
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r03() { CD L; CHasF C; g_CHasF = C; INS; } // W a function object in it
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r04() { CD L; CDerSh C; g_CDerSh = static_cast<CDerSh &&>(C); INS; } // W moved: a shared owner in it
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void r05() { CD L; CV C; auto f = [&C] { C.f_Run(); }; g_f3 = f; INS; } // W a copied closure shares what it captured by reference
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:66: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void r06() { CD L; CNum C; auto f = [&C] { C.f_Insert(CFo()); }; auto g = f; g_f3 = g; INS; } // W by a copy of the copy
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:88: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void r07() { CD L; CBaseP C; CBaseP D = C; g_CBaseP = D; INS; } // W through a local copy
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
CVoid r08() { CD L; CVoid C; if (g_b) return C; INS; return CVoid(); } // W returned before
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
