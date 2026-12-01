// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/rb2.cpp, U5): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// (b) refused functions whose connection to the rule is an implicit call.
#pragma clang diagnostic ignored "-Wvla-cxx-extension"
inline constexpr int gc_X = 1;
struct B10 { B10(DMibStaticStorage int const *_p) : m_p(_p) {} DMibStaticStorage int const *m_p = nullptr; };
struct D10 : B10 { using B10::B10; };
struct W11 { W11(DMibStaticStorage int const *_p); };
void fg_TakeW11(W11);
struct O12 { O12 &operator<<(DMibStaticStorage int const *_p); };
struct P13 { static void *operator new(__SIZE_TYPE__ _n, DMibStaticStorage int const *_p); static void operator delete(void *); };
struct E14 { int m_i = 0; void f(DMibStaticStorage this E14 const &_Self); };
struct C15 { C15(DMibStaticStorage int const *_p, long); C15(int const *_p, int _n); };
struct CPoly { virtual ~CPoly(); };
namespace std { class type_info { public: virtual ~type_info(); }; }
CPoly &fg_NeedRef(DMibStaticStorage int const *_p);
void g1(int _n) { int L = 0; int V[_n]; (void)V; D10 d(&L); (void)d; } // B inheriting constructor
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g1' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
void g2(int _n) { int L = 0; int V[_n]; (void)V; fg_TakeW11(&L); } // B converting constructor
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g2' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
void g3(int _n, O12 &_o) { int L = 0; int V[_n]; (void)V; _o << &L; } // B operator
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'g3' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
void g4(int _n) { int L = 0; int V[_n]; (void)V; delete new (&L) P13; } // B placement operator new
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g4' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
void g5(int _n) { E14 Local; int V[_n]; (void)V; Local.f(); } // B explicit object
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g5' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
C15::C15(int const *_p, int _n) : C15(_p, 0L) { int V[_n]; (void)V; } // B delegating
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'C15' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified o{{.*}}
void g6(int _n) { int L = 0; int V[_n]; (void)V; (void)typeid(fg_NeedRef(&L)); } // B typeid
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g6' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
W11 g7(int _n) { int L = 0; int V[_n]; (void)V; return &L; } // B return conversion
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'g7' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
void g8(int _n) { int L = 0; int V[_n]; (void)V; W11 w = &L; (void)w; } // B copy-initialization
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g8' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
void g9(int _n) { int L = 0; int V[_n]; (void)V; W11 a[1] = {&L}; (void)a; } // B array element
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g9' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
