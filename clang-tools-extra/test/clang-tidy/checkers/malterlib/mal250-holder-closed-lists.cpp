// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The walk of a local holder has two closed lists: what a use of it can do, and which visitors can't be given what it holds.
// Whatever is not on a list lets it leave, also before the holder is given anything. W: reported, C: clean.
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
struct CNd { CFo m_f; CNd *m_pParent = nullptr; CNd(); CNd(CNd *_pParent); ~CNd(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Link(CNd &_Parent); void f_LinkP(CNd *_pParent); void f_Run(); void f_SetN(int); }; inline CNd g_Root; void fg_CRef(CV const &); int fg_CountD(DMibNotGivenBack CV const &_v); void fg_RunIP(DMibRunsGivenFunctionInPlace CFo const &_f);
#define IN2 CH2 C; C.f_Insert(F)
// The exemptions of the visitors.
void e01() { CD L; IN2; CLogV V("a"); C.f_1(V); } // W a named logger: made of a character pointer, its template takes the content
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void e02() { CD L; IN2; CLogC V("a"); C.f_1b(V); } // W the same, no template
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void e03() { CD L; IN2; CStrm S; C.f_2(S); } // W a template operator <<
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void e04() { CD L; IN2; CStrmF S; C.f_3(S); } // W an operator << of the content
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void e05() { CD L; IN2; CCol V; C.f_4(V); } // W it can hold it itself, and gives it on
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void e06() { CD L; IN2; CVis V; C.f_5(CRefV{V}); } // W a reference to a visitor
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void e07() { CD L; IN2; CNoteV V; C.f_6(V); } // W beside a name
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void e08() { CD L; IN2; CKeepC V; C.f_7(V); } // W its template can take anything
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void e09() { CD L; IN2; CStrg S("a"); C.f_8(S); C.f_9(S); } // W not listed as a string
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// The order.
void s01() { CD L; CNd C; C.f_Link(g_Root); C.f_Insert(F); } // W its own function, given what can keep its address
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s02() { CD L; CNd C; C.f_LinkP(&g_Root); C.f_Insert(F); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s03() { CD L; CNd C(&g_Root); C.f_Insert(F); } // W its constructor
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s04() { CD L; CNd P; CNd C; C.f_Link(P); C.f_Insert(F); } // W a local whose destructor can use it
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void s05() { CD L; CNd C; C.f_Run(); C.f_SetN(2); C.f_Insert(F); } // W known false until 7.2.1g: given nothing that can keep it
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void s06() { CD L; CV C; (void)fg_CountD(C); INS; } // W known false until 7.2.1g: declared
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void s07() { CD L; CV C; fg_RunIP(C.m_f); INS; } // W known false until 7.2.1g: run in place
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void s08() { CD L; CV C; CV D; if (&C == &D) return; INS; } // W known false until 7.2.1g: compared
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void s09() { CD L; CV C; int n = C.m_n; g_n = n; INS; } // W known false until 7.2.1g: read
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// The address.
void p01() { CD L; CV C; COut o; CV *p; p = &C; o.m_i.m_p = p; INS; } // W by a pointer assigned later
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p02() { CD L; CV C; CV *p = &C; fg_RegPP(&p); INS; } // W the pointer's own address
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p03() { CD L; CV C; CPl i{&C}; COut o{i}; INS; } // W copied in an initializer
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p04() { CD L; CV C; CPl i{&C}; fg_RegPl(i); INS; } // W given by value
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p05() { CD L; CV C; CPl i{&C}; fg_RegPlC(i); INS; } // W given to const
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p06() { CD L; CV C; CPl i{&C}; COut o; o.m_i.m_p = i.m_p; INS; } // W by its member
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p07() { CD L; CV C; CPl i{&C}; CPl j = i; COut o; o.m_i = j; INS; } // W by a copy of a copy
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p08() { CD L; CV C; CV *a[1] = {&C}; fg_RegA(a); INS; } // W by an array
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p09() { CD L; CV C; CPl i{&C}; g_Pl = i; INS; } // W into a global
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p10() { CD L; CV C; fg_RegPl(CPl{&C}); INS; } // W a temporary by value
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p11() { CD L; CV C; g_Pl.m_p = &C; INS; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void p12() { CD L; CV C; CV *p; p = &C; INS; p->f_Run(); } // W known false until 7.2.1g: a plain local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void p13() { CD L; CV C; CPl i{&C}; INS; i.m_p->f_Run(); } // W known false until 7.2.1g: a plain object
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void p14() { CD L; CV C; CV *p = &C; auto l = [p] { g_V = *p; }; INS; l(); } // W captured before
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
