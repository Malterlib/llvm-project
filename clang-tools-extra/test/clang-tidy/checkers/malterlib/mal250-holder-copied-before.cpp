// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A copy of a holder made before the holder is given anything holds nothing of it, where the copy is one the compiler makes all
// through; one that is written, a member's too, can keep the address. W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) { } CFo(CFo const &); CFo(CFo &&); CFo &operator=(CFo const &); void operator()() const; void *m_p; };
struct CRef { CRef(); template <typename F> CRef(F &_f) : m_p(&_f) { } void *m_p; }; // copied by the compiler all through
struct CDef { CRef m_f; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CDef2 { CDef2(); CDef2(CDef2 const &) = default; CDef2(CDef2 &&) = default; CDef2 &operator=(CDef2 const &) = default; CDef2 &operator=(CDef2 &&) = default; CRef m_f; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CUser { CUser(); CUser(CUser const &); CUser(CUser &&); CUser &operator=(CUser const &); CUser &operator=(CUser &&); CFo m_f; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CDeep { CUser m_u; void f_Insert(DMibKeepsArgument CFo &&_f); }; extern CDeep g_Deep; extern CDef g_Def; extern CDef2 g_Def2; extern CUser g_User; struct CD { int m_V; ~CD(); };
#define INS C.f_Insert([&] { (void)L; })
void c1() { CD L; CDef C; g_Def = C; INS; } // W the copy shares what its pointer points to (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c2() { CD L; CDef2 C; g_Def2 = C; INS; } // W the copy shares what its pointer points to (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c3() { CD L; CDef C; g_Def = static_cast<CDef &&>(C); INS; } // W the copy shares what its pointer points to (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c4() { CD L; CDef C; auto *p = new CDef(C); INS; (void)p; } // W the copy shares what its pointer points to (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c5() { CD L; CDef C; CDef D = C; INS; } // W the copy shares what its pointer points to (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w1() { CD L; CUser C; g_User = C; INS; } // W an assignment that is written
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w2() { CD L; CUser C; g_User = static_cast<CUser &&>(C); INS; } // W a move that is written
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w3() { CD L; CUser C; auto *p = new CUser(C); INS; (void)p; } // W a constructor that is written
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w4() { CD L; CDef C; INS; g_Def = C; } // W after it
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void w5() { CD L; CDef C; INS; auto *p = new CDef(C); (void)p; } // W after it
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void w6() { CD L; CDef C; for (int i = 0; i < 2; ++i) { g_Def = C; INS; } } // W the next round copies it
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w7() { CD L; CDef2 C; INS; g_Def2 = static_cast<CDef2 &&>(C); } // W moved after it
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void c6(bool b) { CD L; CDef C; if (b) g_Def = C; else INS; } // W the copy shares what its pointer points to (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c7() { CD L; for (int i = 0; i < 2; ++i) { CDef C; g_Def = C; INS; } } // W the copy shares what its pointer points to (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w8() { CD L; CDef C; auto &R = C; R.f_Insert([&] { (void)L; }); g_Def = C; } // W given by another name
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void w9() { CD L; CDef C; auto f = [&] { INS; }; f(); g_Def = C; } // W given in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); k{{.*}}
void w10() { CD L; CDef D; D.f_Insert([&] { (void)L; }); CDef C = D; g_Def = C; } // W made with what holds it
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void w11() { CD L; CDef C; CDef *p = &C; p->f_Insert([&] { (void)L; }); g_Def = C; } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void w12(int n) { CD L; CDef C; Again: g_Def = C; INS; if (--n) goto Again; } // W back to it
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w13() { CD L; CDef C; auto l = [&] { (void)L; }; C.m_f = l; g_Def = C; } // W its member
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w14() { CD L; auto l = [&] { (void)L; }; CDef C{CRef(l)}; g_Def = C; } // W made with it
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w15() { CD L; CDeep C; g_Deep = C; INS; } // W defaulted, but a member's copy is written
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w16() { CD L; CDeep C; auto *p = new CDeep(C); INS; (void)p; } // W the same, constructed
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
