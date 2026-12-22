// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The ways past the list of harmless uses of a local holder of a closure (R88): what else a member function of it is given (a
// closure that gets the content, a sink that points outside), a guard attached without a constructor call, a base or the bytes of
// it, an integer made from its address, inline assembly, a result of what runs it in place. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CI { virtual void f_Out(); virtual ~CI(); }; struct CPlain { int m_k; }; struct CVec; struct CSink { CVec *m_pOut; }; struct CProxy { void *m_pRaw; }; struct CIter { CFo *m_p; CFo &operator * () const; CIter &operator ++ (); bool operator != (CIter const &) const; };
struct CVec { CFo m_f; int m_n = 0; CVec(); CVec(CVec const &); CVec &operator = (CVec const &); ~CVec(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); bool operator == (CVec const &_o) const;
	CFo &f_Get(); CFo const &f_GetC() const; CFo *f_Ptr(); CProxy f_Proxy(); void *f_Raw(); CIter begin(); CIter end(); operator CFo () const; explicit operator CFo const & () const; void f_CopyTo(CVec &_o) const; void f_CopyToV(CSink _s) const; void f_CopyToC(CSink const &_s) const; void f_CopyToR(CVec &&_o) const; template <typename F> void f_ForEach(F &&_f) { _f(m_f); } template <typename F> void f_ForEachIP(DMibRunsGivenFunctionInPlace F const &_f); void f_Visit(DMibRunsGivenFunctionInPlace TCFunction<void (CFo &)> const &_f); void f_VisitP(void (*_pf)(CFo &)); };
struct CImp : CI { CVec m_v; void f_Out() override; }; struct CDerP : CPlain { CVec m_v; };
extern bool g_b; inline CVec g_Vec; inline CFo g_f; inline CProxy g_Proxy; inline void *g_pV; inline int g_n; inline __UINTPTR_TYPE__ g_u; void fg_Swap(CVec &, CVec &); void fg_GiveOut(CFo &_f);
struct CAgg { CVec &m_r; ~CAgg() { g_Vec = m_r; } }; struct CAggP { CVec *m_p = nullptr; ~CAggP() { if (m_p) g_Vec = *m_p; } void f_Attach(CVec &_r) { m_p = &_r; } void f_Flush() { g_Vec = *m_p; } }; CAggP fg_MakeGuard(CVec &_r); struct CEmpty { ~CEmpty(); };
void fg_Iface(CI &_i); void fg_IfaceC(CI const &_i); void fg_Plain(CPlain &_p); void fg_Bytes(char const *_p, int _n); void fg_BytesM(char *_p, int _n);
inline int fg_NGB(DMibNotGivenBack CVec const &_x) { g_Vec = _x; return 0; } // W ngb1: a copy of the content in the body of a declared one
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'fg_NGB' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part {{.*}}
inline int fg_NGBm(DMibNotGivenBack CVec &_x) { g_Vec = _x; return 0; } // W ngb2: changeable
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'fg_NGBm' is declared not to give back what '_x' is given (DMibNotGivenBack), but here it may store that argument, a part{{.*}}
int fg_NGBx(DMibNotGivenBack CVec const &_x); template <typename F> F const &fg_RunGives(DMibRunsGivenFunctionInPlace DMibReturnsPart() F const &_f) { _f(); return _f; }
#define INS C.f_Insert([&] { (void)L; })
inline void n01() { CD L; CVec C; INS; g_f = C.f_Get(); } // W a getter
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void n02() { CD L; CVec C; INS; g_f = C.f_GetC(); } // W to const
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void n03() { CD L; CVec C; INS; g_f = *C.f_Ptr(); } // W a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void n04() { CD L; CVec C; INS; g_Proxy = C.f_Proxy(); } // W a class with a void pointer
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
inline void n05() { CD L; CVec C; INS; g_pV = C.f_Raw(); } // W void pointer
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'C' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:47: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
inline void n06() { CD L; CVec C; INS; for (auto &f : C) g_f = f; } // W range for
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void n07() { CD L; CVec C; INS; auto i = C.begin(); g_f = *i; } // W iterator
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void n08() { CD L; CVec C; INS; g_f = C; } // W a conversion operator
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void n09() { CD L; CVec C; INS; g_f = static_cast<CFo const &>(C); } // W an explicit one
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void s01() { CD L; CVec C; INS; C.f_ForEach([](CFo &f) { g_f = f; }); } // W a closure is given the content
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void s02() { CD L; CVec C; INS; C.f_ForEachIP([](CFo &f) { g_f = f; }); } // W declared in place, no body
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void s03() { CD L; CVec C; INS; C.f_Visit([](CFo &f) { g_f = f; }); } // W type erased
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void s04() { CD L; CVec C; INS; C.f_VisitP(&fg_GiveOut); } // W a function pointer
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void s05() { CD L; CVec C; INS; C.f_CopyToV(CSink{&g_Vec}); } // W a sink by value
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void s06() { CD L; CVec C; INS; C.f_CopyToC(CSink{&g_Vec}); } // W a sink to const
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void s07() { CD L; CVec C; INS; C.f_CopyToR(static_cast<CVec &&>(g_Vec)); } // W by rvalue reference
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void s08() { CD L; CVec C; INS; C.f_CopyTo(g_Vec); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void s09() { CD L; CVec C; INS; CSink S{&g_Vec}; C.f_CopyToV(S); } // W a local sink that points outside
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void s10() { CD L; CVec C; INS; C.f_ForEach([](CFo &f) { f(); }); } // W known false until 7.2.1g: only run
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void s11() { CD L; CVec C; INS; C.f_ForEach([&](CFo &f) { ++g_n; f(); }); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void w01() { CD L; CVec C; CVec D; INS; fg_Swap(C, D); g_Vec = D; } // W swapped with one that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void w02(CVec &_p) { CD L; CVec C; INS; fg_Swap(C, _p); } // W with a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void w03(CVec _p) { CD L; CVec C; INS; fg_Swap(C, _p); } // W a parameter by value ends after L
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void w04() { CD L; CVec C; CVec D; CVec &r = g_b ? D : g_Vec; INS; fg_Swap(C, r); } // W may be the global
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void w05() { CD L; CVec C; CVec D; INS; fg_Swap(C, D); fg_Swap(D, g_Vec); } // W twice
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void k01() { CD L; CVec C; INS; g_Vec.f_Insert(static_cast<CFo &&>(C.m_f)); } // W kept by a global
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
inline void k02(CVec &_p) { CD L; CVec C; INS; _p.f_Insert(static_cast<CFo &&>(C.m_f)); } // W by a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
inline void k03() { CVec D; CD L; CVec C; INS; D.f_Insert(static_cast<CFo &&>(C.m_f)); } // W by a local that ends later
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void k04() { CD L; CVec C; CVec D; INS; D.f_Insert(static_cast<CFo &&>(C.m_f)); } // W known false until 7.2.1g: by a later local
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k05() { CD L; CVec C; CVec D; INS; D.f_Insert(static_cast<CFo &&>(C.m_f)); g_Vec = D; } // W which leaves
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void g01() { CD L; CVec C; CAgg g{C}; INS; } // W an aggregate guard before the insert
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void g02() { CD L; CVec C; CAggP g; g.m_p = &C; INS; } // W attached by a store
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void g03() { CD L; CVec C; CAggP g; g.f_Attach(C); INS; } // W attached by a member function
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void g04() { CD L; CVec C; auto g = fg_MakeGuard(C); INS; } // W made by a function
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void g05() { CD L; CVec C; CAggP g; g.f_Attach(C); INS; g.f_Flush(); } // W used after
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void g06() { CD L; CVec C; CAgg g{C}; } // C nothing inserted
inline void g07() { CD L; CVec C; CAggP g{&C}; INS; g.f_Flush(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void t01() { CD L; CImp C; C.m_v.f_Insert([&] { (void)L; }); fg_Iface(C); } // W by a polymorphic base
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void t02() { CD L; CImp C; C.m_v.f_Insert([&] { (void)L; }); fg_IfaceC(C); } // W to const
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void t03() { CD L; CDerP C; C.m_v.f_Insert([&] { (void)L; }); fg_Plain(C); } // W by a plain base
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void t04() { CD L; CVec C; INS; fg_Bytes((char const *)&C, sizeof(C)); } // W its bytes
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void t05() { CD L; CVec C; INS; fg_BytesM((char *)&C, sizeof(C)); } // W its bytes, changeable
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void t06() { CD L; CVec C; INS; auto u = (__UINTPTR_TYPE__)&C; g_Vec = *(CVec *)u; } // W by an integer local
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void t07() { CD L; CVec C; INS; asm volatile("" : : "r"(&C) : "memory"); } // W inline assembly
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void b01() { CD L; CVec C; INS; g_n = fg_NGB(C); } // W known false until 7.2.1g: the body is reported: ngb1
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void b02() { CD L; CVec C; INS; g_n = fg_NGBm(C); } // W known false until 7.2.1g: the body is reported: ngb2
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void b03() { CD L; CVec C; INS; g_f = fg_RunGives(C.m_f); } // W run in place and given back
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
inline void p01() { CD L; CVec C; INS; g_n = fg_NGBx(C); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void p02() { CD L; CVec C; INS; C.f_Run(); C.f_Get()(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void p03() { CD L; CVec C; INS; CVec D; C.f_CopyTo(D); D.f_Run(); } // W the other local gets its address
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
