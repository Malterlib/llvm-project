// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A local number given by reference isn't viewed by a result that is a pointer to void or to bytes (R221). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
namespace std { enum class byte : unsigned char {}; } using umint = __SIZE_TYPE__; struct CBlock { int m_n; }; enum class EF { mc_A }; struct CVw { umint const *m_p; ~CVw(); };
void *fg_V(umint &_n); void *fg_VP(umint *_p); void const *fg_VC(umint &_n); char *fg_C(umint &_n); unsigned char *fg_U(umint &_n); char const *fg_CC(umint &_n); umint *fg_N(umint &_n); int *fg_I(umint &_n); CBlock *fg_B(umint &_n); CBlock &fg_BR(umint &_n); CVw fg_W(umint &_n); void *fg_VK(umint const &_n); void *fg_E(EF &_e); void *fg_Bo(bool &_b); void *fg_D(double &_d); void *fg_S(CBlock &_b); void *fg_A(umint (&_a)[2]); void *fg_Pt(int *&_p);
void *fg_Part(DMibReturnsPart() umint &_n); inline void *g_p; struct CA { static void *fs_R(void *_pM, umint &_n, int _f); void *f_M(umint &_n); }; void *fg_T(auto &_n); std::byte *fg_By(umint &_n);
void *a01() { umint n = 1; return fg_V(n); } // C an in/out size beside an allocation (R221)
char *a02() { umint n = 1; return fg_C(n); } // C bytes
umint *a03() { umint n = 1; return fg_N(n); } // C|W the number's own type
// CHECK-MESSAGES-ON: :[[@LINE-1]]:36: warning: 'n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
CBlock &a04() { umint n = 1; return fg_BR(n); } // C|W a class by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:37: warning: 'n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void *a05() { umint n = 1; return fg_VP(&n); } // C|W given by pointer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:35: warning: 'n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void const *a06() { umint n = 1; return fg_VC(n); } // C
unsigned char *a07() { umint n = 1; return fg_U(n); } // C
char const *a08() { umint n = 1; return fg_CC(n); } // C
int *a09() { umint n = 1; return fg_I(n); } // C
CBlock *a10() { umint n = 1; return fg_B(n); } // C
CVw a11() { umint n = 1; return fg_W(n); } // C
void *a12() { umint n = 1; return fg_VK(n); } // C
void *a13() { EF n = EF::mc_A; return fg_E(n); } // C an enumeration
void *a14() { bool n = true; return fg_Bo(n); } // C
void *a15() { double n = 1; return fg_D(n); } // C
void *a16() { umint n = 1; return fg_Part(n); } // C|W declared
// CHECK-MESSAGES-ON: :[[@LINE-1]]:35: warning: 'n' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
void *a17() { CBlock b; return fg_S(b); } // C|W an object
// CHECK-MESSAGES-ON: :[[@LINE-1]]:32: warning: 'b' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void *a18() { umint a[2]; return fg_A(a); } // C|W an array
// CHECK-MESSAGES-ON: :[[@LINE-1]]:34: warning: 'a' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void *a19() { int *p = nullptr; return fg_Pt(p); } // C|W a pointer isn't a number
// CHECK-MESSAGES-ON: :[[@LINE-1]]:40: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void *a20(void *_p) { umint n = 1; return CA::fs_R(_p, n, 0); } // C a static member
void *a21(CA &_a) { umint n = 1; return _a.f_M(n); } // C a member function
void *a22() { umint n = 1; void *p = fg_V(n); return p; } // C by a local
void a23() { umint n = 1; g_p = fg_V(n); } // C kept
void *a24() { umint n = 1; return fg_T(n); } // C a template
std::byte *a25() { umint n = 1; return fg_By(n); } // C
void *a26() { CBlock b; return fg_V(reinterpret_cast<umint &>(b)); } // C|W not a whole number
// CHECK-MESSAGES-ON: :[[@LINE-1]]:32: warning: 'b' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void *a27() { umint n = 1; umint &r = n; return fg_V(r); } // C by a name
void *a28() { umint n = 1; auto l = [&] { return fg_V(n); }; return l(); } // C|W known (right: C|C) in a closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:69: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'n' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
umint *a29() { umint n = 1; return reinterpret_cast<umint *>(fg_V(n)); } // C
struct CData { int m_Len = 0; }; void *operator new (__SIZE_TYPE__, void *_p) noexcept; void *fg_Thread(int const &_P, umint &_UID);
struct CStrD { CData *m_pData; void f_1(int _n) { umint Len = _n; m_pData = (CData *)(CA::fs_R(m_pData, Len, 1)); } void f_2(int _n) { umint NewLen = _n; CData *pNew = new(fg_V(NewLen)) CData(); m_pData = pNew; } }; // C a string's own storage
struct CState { void *m_pThread; umint m_UID; }; inline CState g_State;
void a30() { void *pThread = nullptr; umint UID = 0; pThread = fg_Thread(1, UID); g_State.m_pThread = pThread; g_State.m_UID = UID; } // C a thread beside its number
void a31(CStrD &_s) { umint Len = 1; _s.m_pData = (CData *)fg_VP(&Len); } // C|W given by its address
// CHECK-MESSAGES-ON: :[[@LINE-1]]:51: warning: 'Len' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that{{.*}}
void a32() { umint n = 1; g_p = fg_Part(n); } // C|W declared
// CHECK-MESSAGES-ON: :[[@LINE-1]]:33: warning: 'n' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturns{{.*}}
