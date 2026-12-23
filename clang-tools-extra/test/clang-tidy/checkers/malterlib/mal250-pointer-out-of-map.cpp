// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// A pointer that a closure copies out of a map it is given is no view of the map (7.5.3). With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using namespace NMib::NContainer; struct CGr { CGr *m_pParent; int m_n; }; using MG = TCMap<int, CGr>; using MP = TCMap<int, CGr *>; extern bool g_b; struct CW { MG m_G; CGr *m_pRoot; }; inline CGr *g_p; struct CWs { MG m_G; }; CWs &fg_W();
void a01(MG &_G) { MP M; auto f = [](MG &o_G, MP &o_M) { auto &O = o_G[1]; auto p = o_M.f_FindEqual(2); if (p) O.m_pParent = *p; }; f(_G, M); } // C|C the real one
void a02(MG &_G) { MP M; auto f = [&] { auto &O = _G[1]; auto p = M.f_FindEqual(2); if (p) O.m_pParent = *p; }; f(); } // C|C captured
void a03(MG &_G) { MP M; auto &O = _G[1]; auto p = M.f_FindEqual(2); if (p) O.m_pParent = *p; } // C|C no closure
void a04(MG &_G) { MP M; auto f = [](MG &o_G, MP &o_M) { o_G[1].m_pParent = o_M[2]; }; f(_G, M); } // C|C by the index
void a05() { MG G; MP M; auto f = [](MG &o_G, MP &o_M) { auto &O = o_G[1]; auto p = o_M.f_FindEqual(2); if (p) O.m_pParent = *p; }; f(G, M); } // C|C both local
void a06() { MP M; auto f = [](MP &o_M) { auto p = o_M.f_FindEqual(2); if (p) g_p = *p; }; f(M); } // C|C into a global
void a07() { MP M; auto f = [](MP &o_M) { auto *p = o_M[2]; g_p = p; }; f(M); } // C|C by a local
void a08() { MP M; auto f = [](MP &o_M) { auto &r = o_M[2]; g_p = r; }; f(M); } // C|C by a reference
void a09() { MP M; auto f = [](MP &o_M) { for (auto *p : o_M) g_p = p; }; f(M); } // C|C ranged
void a10(MG &_G) { MP M; auto f = [](MG &o_G, MP &o_M) { auto p = (o_M[1] = &o_G[1]); g_p = p; }; f(_G, M); } // C|C what is put there
void a11(CWs *_pW) { CGr *pPar = nullptr; auto f = [&](CWs *_p) { auto &W = *_p; auto &g = W.m_G[1]; g.m_pParent = pPar; pPar = &g; }; f(_pW); } // C|C behind a pointer parameter
void a12(CWs *_pW) { CGr *pPar = nullptr; auto &W = *_pW; auto &g = W.m_G[1]; g.m_pParent = pPar; pPar = &g; } // C|C the same without
void a13() { CGr *pPar = nullptr; auto f = [&](CWs *_p) { for (int i = 0; i < 2; ++i) { auto &g = _p->m_G[i]; g.m_pParent = pPar; pPar = &g; } }; f(&fg_W()); } // C|C in a loop
CGr *a14(CWs *_pW) { auto f = [&](CWs *_p) -> CGr * { CGr *pPar = nullptr; auto &W = *_p; auto &g = W.m_G[1]; g.m_pParent = pPar; pPar = &g; return pPar; }; return f(_pW); } // C|W known (right: C|C) given back
// CHECK-MESSAGES-ON: :[[@LINE-1]]:165: warning: 'f' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a15() { auto f = [&](CWs *_p) { CGr *pPar = nullptr; for (int i = 0; i < 2; ++i) { auto &g = _p->m_G[i]; g.m_pParent = pPar; pPar = &g; } }; f(&fg_W()); } // C|C its own local
void w01() { MG M; auto f = [](MG &o_M) { g_p = o_M.f_FindEqual(2); }; f(M); } // C|W an entry
// CHECK-MESSAGES-ON: :[[@LINE-1]]:49: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w02() { MG M; auto f = [](MG &o_M) { g_p = &o_M[2]; }; f(M); } // C|W 
// CHECK-MESSAGES-ON: :[[@LINE-1]]:49: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w03(MG &_G) { MG M; auto f = [](MG &o_G, MG &o_M) { o_G[1].m_pParent = &o_M[2]; }; f(_G, M); } // C|W 
// CHECK-MESSAGES-ON: :[[@LINE-1]]:77: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w04(MG &_G) { CGr L; auto f = [](MG &o_G, CGr &_l) { o_G[1].m_pParent = &_l; }; f(_G, L); } // C|W 
// CHECK-MESSAGES-ON: :[[@LINE-1]]:78: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w05(MG &_G) { CGr L; CGr *q = &L; auto f = [](MG &o_G, CGr *&_q) { o_G[1].m_pParent = _q; }; f(_G, q); } // C|W a pointer to a local, by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:92: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w06(MG &_G) { CGr L; CGr *q = &L; auto f = [](MG &o_G, CGr **_q) { o_G[1].m_pParent = *_q; }; f(_G, &q); } // C|W by its address
// CHECK-MESSAGES-ON: :[[@LINE-1]]:92: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w07() { auto f = [](CWs _w) { g_p = &_w.m_G[1]; }; f(CWs()); } // C|W its own copy
// CHECK-MESSAGES-ON: :[[@LINE-1]]:42: warning: '_w' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void w08() { CWs W; auto f = [](CWs *_p) { auto &g = _p->m_G[1]; g_p = &g; }; f(&W); } // C|W behind the pointer a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:72: warning: 'W' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct CVw { CGr const *m_p; }; inline CVw g_Vw; struct CVk { CGr const *m_p; CVk(DMibKeepsArgument CGr const &_r); CVk(CVk const &); CVk &operator = (CVk const &); }; void fg_KeepP(DMibKeepsArgument CGr *_p);
void w09() { CGr L; auto f = [](CVw const &_v) { g_Vw = _v; }; f(CVw{&L}); } // C|W a view given
// CHECK-MESSAGES-ON: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void w10() { CGr L; CVw V{&L}; auto f = [](CVw const &_v) { g_Vw = _v; }; f(V); } // C|W a named view
// CHECK-MESSAGES-ON: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void w11() { CGr L; CVw V{&L}; auto f = [](CVw const &_v) { g_Vw.m_p = _v.m_p; }; f(V); } // C|W its pointer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:72: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w12() { CGr L; MP M; M[1] = &L; auto f = [](MP &o_M) { g_p = o_M[1]; }; f(M); } // C|C known (right: C|W) a pointer to a local in the map (a miss)
void w13() { CGr L; CGr *A[2] = {&L, &L}; auto f = [](CGr *(&_a)[2]) { g_p = _a[1]; }; f(A); } // C|W an array of pointers
// CHECK-MESSAGES-ON: :[[@LINE-1]]:78: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w14() { CGr L; auto f = [](CGr *_p) { fg_KeepP(_p); }; f(&L); } // C|W given on
// CHECK-MESSAGES-ON: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void w15() { CGr L; CGr *q = &L; auto f = [&] { g_p = q; }; f(); } // C|W a captured pointer
// CHECK-MESSAGES-ON: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w16() { MG M; auto &r = M[1]; auto f = [&] { g_p = &r; }; f(); } // C|W a captured reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:57: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w17() { MG M; auto f = [](MG &o_M) { for (auto &r : o_M) g_p = &r; }; f(M); } // C|W an entry, ranged
// CHECK-MESSAGES-ON: :[[@LINE-1]]:69: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a16() { MP M; auto f = [](MP &o_M) { fg_KeepP(o_M[1]); }; f(M); } // C|C given on
void a17() { TCVector<CGr *> V; auto f = [](TCVector<CGr *> &o_V) { g_p = o_V[1]; }; f(V); } // C|C a vector
void a18() { MP M; auto f = [&](MP const &_M) { auto *p = _M.f_FindEqual(1); if (p) g_p = *p; }; f(M); } // C|C const
