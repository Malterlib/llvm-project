// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// What is copied out of a place or given beside a view is no view of it: the forms of the framework. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using umint = __SIZE_TYPE__; struct CCx; struct CSs; CSs *fg_SslNew(CCx *_p); template <typename F> void fg_Prot(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
struct CPc { char const *mp_p; void f_SetStart(DMibKeepsArgument char const *_p) { mp_p = _p; } }; inline CPc g_Pc; inline char const *g_pc; inline void *g_pv; inline void **g_ppv; inline char const **g_ppc;
void a01(CPc &_C, char const *_pParse) { char const *pParse = _pParse; auto f = [&](char const *_pB) { if (_pB) _C.f_SetStart(pParse); }; f(_pParse); } // C|W the registry (given by pointer to const and kept: as without the closure)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:127: warning: '_pParse' is given by pointer to const, which callers trust not to be kept beyond the call, but what it design{{.*}}
void a02(CPc &_C, char const *_pParse) { auto f = [&] { _C.f_SetStart(_pParse); }; f(); } // C|W the parameter itself (given by pointer to const and kept: as without the closure)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:71: warning: '_pParse' is given by pointer to const, which callers trust not to be kept beyond the call, but what it design{{.*}}
void a03(CPc &_C, char const *&_pParse) { char const *pParse = _pParse; auto f = [&] { _C.f_SetStart(pParse); }; f(); _pParse = pParse; } // C|C a reference to a pointer
void a04(void *_p) { auto f = [&] { g_pv = _p; }; f(); } // C|C a pointer to void
struct CSe { CSs *mp_p; CCx *mp_c; CSe(CCx *_pC) : mp_p(nullptr), mp_c(_pC) { fg_Prot([&]() -> decltype(auto) { mp_p = fg_SslNew(_pC); }); } }; // C|C a new object
struct CPt; struct CTl { void *m_pv; CPt *m_pO; umint const *m_pn; }; template <typename T> struct TCPool { template <typename... P> T *f_New(P &&..._P); }; struct CPt { TCPool<CTl> m_Pool; CTl *f_Get(umint _Id) { CTl *p = m_Pool.f_New(_Id, this); if (!p) return nullptr; return p; } }; // C|C a new object beside a number
void w01(void *_p) { auto f = [&] { g_ppv = &_p; }; f(); } // C|W its own address
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void w02(void *_p) { auto f = [&] { g_pv = &_p; }; f(); } // C|W the same as void
// CHECK-MESSAGES-ON: :[[@LINE-1]]:44: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void w03(char const *_p) { auto f = [&] { g_ppc = &_p; }; f(); } // C|W known (right: W|W)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:51: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
void w04() { char L[4]; auto f = [&] { g_pc = L; }; f(); } // C|W a local buffer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w05(void *_p) { void *q = &_p; auto f = [&] { g_pv = q; }; f(); } // C|W by a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:59: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void w06(CPc &_C) { char L[4]; char const *p = L; auto f = [&] { _C.f_SetStart(p); }; f(); } // C|W a buffer by a pointer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
struct CAs { CAs(); CAs(char const *_p); ~CAs(); char const *f_GetStr() const; CAs &operator = (char const *_p); }; struct CEn { char const *f_Get(char const *_pN); }; extern bool g_b;
void a05(CEn *_pE) { CAs Ch; char const *p = nullptr; auto fS = [&](char const *_pN, CAs &o_V) -> char const * { char const *v = _pE->f_Get(_pN); if (!v) return nullptr; o_V = v; return o_V.f_GetStr(); }; if (g_b) { CAs Name("x"); p = fS(Name.f_GetStr(), Ch); } (void)p; } // C|C the other argument's (Perforce)
void a06() { CAs Ch; char const *p = nullptr; auto fS = [&](char const *_pN, CAs &o_V) -> char const * { return o_V.f_GetStr(); }; { CAs Name("x"); p = fS(Name.f_GetStr(), Ch); } (void)p; } // C|C small
void w07() { CAs Ch; char const *p = nullptr; auto fS = [&](char const *_pN, CAs &o_V) -> char const * { return _pN; }; { CAs Name("x"); p = fS(Name.f_GetStr(), Ch); } (void)p; } // C|W this one
// CHECK-MESSAGES-ON: :[[@LINE-1]]:113: warning: '_pN' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:142: warning: 'Name' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing {{.*}}
void w08() { char const *p = nullptr; auto fS = [&](char const *_pN, CAs &o_V) -> char const * { return o_V.f_GetStr(); }; { CAs Ch; CAs Name("x"); p = fS(Name.f_GetStr(), Ch); } (void)p; } // C|W the buffer ends
// CHECK-MESSAGES-ON: :[[@LINE-1]]:153: warning: 'Ch' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'C{{.*}}
void d02(CPc &_C, char const *_pParse) { _C.f_SetStart(_pParse); } // C|W direct twin of a02
// CHECK-MESSAGES-ON: :[[@LINE-1]]:56: warning: '_pParse' is given by pointer to const, which callers trust not to be kept beyond the call, but what it design{{.*}}
void d01(CPc &_C, char const *_pParse) { char const *pParse = _pParse; _C.f_SetStart(pParse); } // C|W direct twin of a01
// CHECK-MESSAGES-ON: :[[@LINE-1]]:86: warning: '_pParse' is given by pointer to const, which callers trust not to be kept beyond the call, but what it design{{.*}}
void a07(CPc &_C, char const *&o_pParse, char const *_pStart) { char const *pParse = o_pParse; auto f = [&](char const *_pB) { _C.f_SetStart(pParse); }; for (; *pParse; ++pParse) f(pParse); } // C|C stepped
void a08(CPc &_C, char *_pParse) { char *pParse = _pParse; auto f = [&] { _C.f_SetStart(pParse); }; f(); } // C|C not const
void a09(CPc &_C, DMibKeepsArgument char const *_pParse) { char const *pParse = _pParse; auto f = [&](char const *_pB) { _C.f_SetStart(pParse); }; f(_pParse); } // C|C declared
char const *a10(CPc &_C, DMibReturnsPart() char const *_pParse) { char const *pParse = _pParse; auto f = [&](char const *_pB) { _C.f_SetStart(pParse); }; f(_pParse); return pParse; } // W|W declared to be given back only
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:174: warning: 'a10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be;{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:143: warning: '_pParse' is given by pointer to const, which callers trust not to be kept beyond the call, but what it design{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:174: warning: 'a10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be;{{.*}}
struct CVn { int *m_p; }; int *fg_Id(int *_p);
void w09() { int *p = nullptr; CVn V; auto fS = [&](int *_p, CVn &o_V) -> int * { o_V.m_p = _p; return o_V.m_p; }; { int L = 0; p = fS(&L, V); } (void)p; } // C|W stored in the other, given back from it
// CHECK-MESSAGES-ON: :[[@LINE-1]]:93: warning: 'L' ends with its scope, but what refers to it is kept here in 'V', which is declared in a scope enclosing 'L'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:133: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void w10() { int *p = nullptr; auto fS = [&](int *_p, int *_q) -> int * { int *r = _q; if (g_b) r = _p; return r; }; { int L = 0; p = fS(&L, nullptr); } (void)p; } // C|W by a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:135: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void w11() { int *p = nullptr; auto fS = [&](int *_p) -> int * { return fg_Id(_p); }; { int L = 0; p = fS(&L); } (void)p; } // C|W by a call
// CHECK-MESSAGES-ON: :[[@LINE-1]]:104: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void w12() { int *p = nullptr; auto fS = [&](int &_r) -> int * { auto &s = _r; return &s; }; { int L = 0; p = fS(L); } (void)p; } // C|W by a reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:111: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void w13() { int *p = nullptr; auto fS = [&](auto *_p) { return _p; }; { int L = 0; p = fS(&L); } (void)p; } // C|W generic
// CHECK-MESSAGES-ON: :[[@LINE-1]]:89: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a11() { int *p = nullptr; int K = 0; auto fS = [&](int *_p) -> int * { *_p = 1; return &K; }; { int L = 0; p = fS(&L); } (void)p; } // C|C another
void a12() { int *p = nullptr; int K = 0; auto fS = [&](int *_p, int *_q) -> int * { return _q; }; { int L = 0; p = fS(&L, &K); } (void)p; } // C|C the other argument
