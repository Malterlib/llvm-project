// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// A number given by reference beside a result of bytes, by shape (R221). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
using umint = decltype(sizeof(0)); void *fg_A(umint &_n); void *fg_AP(umint *_n); char *fg_AC(umint &_n); void *fg_AD(DMibReturnsPart() umint &_n); char *fg_ACD(DMibReturnsPart() umint &_n); umint *fg_AU(umint &_n); void const *fg_AcC(umint const &_n); unsigned char *fg_AB(umint &_n); char *fg_CC(char &_c); void *fg_CV(char &_c); struct CS { int m_n; }; void *fg_S(CS &_s); void *fg_AR(umint &&_n); void *fg_Two(umint &_n, CS &_s); void *fg_E(bool &_b); void *fg_D(double &_d); template <typename T> void *fg_T(T &_t); struct CAl { void *f_Alloc(umint &_n); void *f_AllocP(umint *_n); }; inline CAl g_Al; inline void *g_pv; inline umint *g_pu; void **fg_PP(umint &_n); void *&fg_R(umint &_n); signed char *fg_Sc(umint &_n); wchar_t *fg_W(umint &_n);
void a01() { umint n = 1; g_pv = fg_A(n); } // C|C by reference
void a02() { umint n = 1; g_pv = fg_AP(&n); } // C|W by address
// CHECK-MESSAGES-ON: :[[@LINE-1]]:34: warning: 'n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a03() { umint n = 1; g_pv = fg_AC(n); } // C|C a char pointer
void a04() { umint n = 1; g_pv = fg_AD(n); } // C|W declared
// CHECK-MESSAGES-ON: :[[@LINE-1]]:34: warning: 'n' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
void a05() { umint n = 1; g_pv = fg_ACD(n); } // C|W declared, chars
// CHECK-MESSAGES-ON: :[[@LINE-1]]:34: warning: 'n' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
void a06() { umint n = 1; g_pu = fg_AU(n); } // C|W its own type
// CHECK-MESSAGES-ON: :[[@LINE-1]]:34: warning: 'n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { umint n = 1; g_pv = const_cast<void *>(fg_AcC(n)); } // C|C to const
void a08() { umint n = 1; g_pv = fg_AB(n); } // C|C bytes
void a09() { char c = 1; g_pv = fg_CC(c); } // C|W a character's own type
// CHECK-MESSAGES-ON: :[[@LINE-1]]:33: warning: 'c' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a10() { char c = 1; g_pv = fg_CV(c); } // C|C
void a11() { CS s; g_pv = fg_S(s); } // C|W a class
// CHECK-MESSAGES-ON: :[[@LINE-1]]:27: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a12() { umint n = 1; g_pv = fg_AR(static_cast<umint &&>(n)); } // C|C
void a13() { umint n = 1; CS s; g_pv = fg_Two(n, s); } // C|W by the class
// CHECK-MESSAGES-ON: :[[@LINE-1]]:40: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a14() { bool b = false; g_pv = fg_E(b); } // C|C
void a15() { double d = 0; g_pv = fg_D(d); } // C|C
void a16() { umint n = 1; g_pv = fg_T(n); } // C|C a template
void a17() { umint n = 1; g_pv = g_Al.f_Alloc(n); } // C|C a member function
void a18() { umint n = 1; g_pv = g_Al.f_AllocP(&n); } // C|W by address
// CHECK-MESSAGES-ON: :[[@LINE-1]]:34: warning: 'n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a19() { umint a[2] = {}; g_pv = fg_A(a[0]); } // C|C an element
void a20() { struct { umint m_n; } s{}; g_pv = fg_A(s.m_n); } // C|C a member
void a21() { umint n = 1; umint &r = n; g_pv = fg_A(r); } // C|C by a name
void *a22() { umint n = 1; return fg_A(n); } // C|C returned
void *a23() { umint n = 1; return fg_AP(&n); } // C|W returned
// CHECK-MESSAGES-ON: :[[@LINE-1]]:35: warning: 'n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a24() { umint n = 1; g_pv = fg_Sc(n); } // C|C signed chars
void a25() { umint n = 1; g_pv = fg_PP(n); } // C|C a pointer to a pointer
void a26() { umint n = 1; auto l = [&] { return fg_A(n); }; g_pv = l(); } // C|W known (right: C|C) by a closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:68: warning: 'l' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'n' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
