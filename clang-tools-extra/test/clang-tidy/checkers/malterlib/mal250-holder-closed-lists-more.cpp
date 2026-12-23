// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The closed lists of the walk of a local holder (mal250-holder-closed-lists.cpp): its address by every kind of name and of
// plain object, and what its own functions can be given. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
struct CLogV { CLogV(char const *_pName); template <typename T> void f_On(T &_f) { g_f = _f; } }; struct CLogC { CLogC(char const *_pName); void f_On(CFo &_f) { g_f = _f; } }; struct CStrm { template <typename T> CStrm &operator << (T const &_v); }; struct CStrmF { CStrmF &operator << (CFo const &_v); }; struct CCol { CFo m_Last; template <typename T> void f_On(T &_f) { g_f = _f; m_Last = _f; } }; struct CVis { void f_On(CFo &_f) { g_f = _f; } }; struct CRefV { CVis &m_r; }; struct CNoteV { template <typename T> void f_On(char const *_p, T const &_v); }; struct CNumV { template <typename T> void f_Add(int _n, T const *_p = nullptr); void f_N(int); }; struct CKeepC { char const *m_p = nullptr; template <typename T> void f_Keep(char const *_p) { m_p = _p; } };
struct CStrg { CStrg(char const *_p); CStrg &operator += (char const *_p); template <typename T> CStrg &operator += (T const &_v); template <typename T> int f_Find(T const &_v) const; int f_Len() const; };
struct CH2 : CV { void f_1(CLogV &_v); void f_1b(CLogC &_v); void f_2(CStrm &_v) const; void f_3(CStrmF &_v) const; void f_4(CCol &_v); void f_5(CRefV _v); void f_6(CNoteV &_v); void f_7(CKeepC &_v); void f_8(CStrg &_v) const; void f_9(CStrg const &_v); void f_Reg(CH2 *&_o); };
struct CPl { CV *m_p = nullptr; }; struct COut { CPl m_i; ~COut() { if (m_i.m_p) g_V = *m_i.m_p; } }; void fg_RegPl(CPl _p); void fg_RegPlC(CPl const &_p); void fg_RegPP(CV **_pp); void fg_RegA(CV *const *_p); inline CPl g_Pl;
struct CNd { CFo m_f; CNd *m_pParent = nullptr; CNd(); CNd(CNd *_pParent); ~CNd(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Link(CNd &_Parent); void f_LinkP(CNd *_pParent); void f_Run(); void f_SetN(int); }; inline CNd g_Root; struct CCount { int n; template <typename T> void f_On(T &_f) { g_f = _f; } }; struct CWrapV { CCount *m_p; }; struct CH3 : CV { void f_1(CCount &_v); void f_2(CWrapV const &_v); void f_3(int &_n); void f_4(char const *_p); void f_5(CD const &_d); void f_Any(...); void *f_Raw(); }; struct CScope { CV *m_p; CScope(CV *_p); ~CScope(); }; struct CPl2 { CPl m_a[2]; CV &m_r; }; void fg_CRef(CV const &); int fg_CountD(DMibNotGivenBack CV const &_v); void fg_RunIP(DMibRunsGivenFunctionInPlace CFo const &_f);
#define IN2 CH2 C; C.f_Insert(F)
// The exemptions of the visitors.
#define INS3 C.f_Insert(F)
void x01() { CD L; CV C; CPl i{&C}; auto [p] = i; g_pV = p; INS; } // W by a decomposition
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x02() { CD L; CV C; CV *a[1] = {&C}; for (CV *p : a) g_pV = p; INS; } // W by a list
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:69: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x03() { CD L; CV C; auto *q = new CPl{&C}; g_Pl = *q; INS; } // W new
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x04() { CD L; CV C; auto l = [p = &C] { g_pV = p; }; l(); INS; } // W an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); k{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); k{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x05() { CD L; CV C; CScope s(&C); INS; } // W a guard
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x06() { CD L; CV C; CPl2 i{{{&C}, {nullptr}}, C}; g_pV = i.m_a[0].m_p; INS; } // W nested, an array
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:77: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x07() { CD L; CV C; CPl2 i{{{nullptr}, {nullptr}}, C}; g_pV = &i.m_r; INS; } // W a reference member
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:76: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x08() { CD L; CV C; CPl i{&C}; CPl *q = &i; fg_RegPl(*q); INS; } // W by a pointer to the plain object
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x09() { CD L; CV C; CPl i{&C}; CPl &q = i; g_pV = q.m_p; INS; } // W by a reference to it
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:56: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:63: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x10() { CD L; CV C; static CV *p = &C; INS; } // W a static
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x11() { CD L; CV C; CV *p = g_b ? &C : nullptr; g_pV = p; INS; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x12() { CD L; CV C; g_n = (int)(long)&C; INS; } // W an integer
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x13() { CD L; CV C; CPl i{&C}; auto l = [i] { g_pV = i.m_p; }; l(); INS; } // W captured by copy
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:74: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x14() { CD L; CV C; CPl i{&C}; if (i.m_p) i.m_p->f_Run(); INS; } // W known false until 7.2.1g: only used
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void x15() { CD L; CH3 C; CCount V{}; INS3; C.f_1(V); } // W numbers, but its template takes anything
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x16() { CD L; CH3 C; CCount V{}; INS3; C.f_2(CWrapV{&V}); } // W by a pointer in it
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x17() { CD L; CH3 C; int n = 0; C.f_3(n); C.f_4("a"); INS3; } // W known false until 7.2.1g: given nothing that can keep it
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void x18() { CD L; CH3 C; CD d; C.f_5(d); INS3; } // W known false until 7.2.1g: a plain value to const
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void x19() { CD L; CH3 C; C.f_Any(&g_pV); INS3; } // W variadic
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x20() { CD L; CH3 C; void (CH3::*pf)(int &) = &CH3::f_3; int n = 0; (C.*pf)(n); INS3; } // W a function that is not told
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x21(CPl _i) { CD L; CV C; _i.m_p = &C; INS; } // W stored into a member: no plain pointer variable
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'C' ends with its scope, but what refers to it is kept here in '_i', which is declared in a scope enclosing 'C''s and can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'L' ends with its scope, but what refers to it is kept here in '_i', which is declared in a scope enclosing 'L''s and can{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x22() { CD L; CV C; CV *a[2] = {&C, nullptr}; CV **q = a; g_pV = *q; INS; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:75: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x23() { CD L; CV C; CV *a[2] = {&C, nullptr}; a[0]->f_Run(); INS; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void x24() { CD L; CV C; try { throw &C; } catch (CV *p) { g_pV = p; } INS; } // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:72: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void x25() { CD L; CV C; CV D; fg_Swap2(C, D); g_V = D; INS; } // W known false until 7.2.1g: swapped before, D holds nothing
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void x26() { CD L; CV C; CV *p = &C; p = p + 0; CV **pp = &p; g_pV = *pp; INS; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:75: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
