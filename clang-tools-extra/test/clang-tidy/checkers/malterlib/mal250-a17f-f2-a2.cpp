// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, F2 (the fourth engine audit): a view of an annotated slot is followed only if, where it is formed, it
// is an exact place under a named root (a frame object, This, a parameter's referent, a global); otherwise it leaves
// where it is formed.
#include "malterlib-actor-phase.h"
// Attack 2: sources, sinks and has-its-value keyed by declarations.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
int const *g_Plain = &gc_X;
void fg_Need(DMibStaticStorage int const *_p);
void fg_Use(int const *_p);
TCFuture<int> fg_Wait();
struct CBase { DMibStaticStorage int const *m_p = &gc_X; };
struct CMid : CBase { int m_i = 0; };
struct CDer : CMid { int m_j = 0; };
struct CVBase { DMibStaticStorage int const *m_vp = &gc_X; };
struct CVDer : virtual CVBase { int m_k = 0; };
CDer *fg_GetDer();
CVDer *fg_GetVDer();
struct SP { DMibStaticStorage int const *m_p; int const *m_q; };
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initi{{.*}}
// per-place joins
void j1(int const *_pF, bool _b) { int const *Arr[2] = {&gc_X, _pF}; int const *const *pp = _b ? &g_p : &Arr[1]; fg_Need(*pp); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void j2(int const *_pF, int _i) { int const *Arr[3] = {&gc_X, &gc_X, _pF}; fg_Need(Arr[_i]); } // B (plain array: not a source anyway)
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void j3(int const *_pF, bool _b) { SP s{&gc_X, _pF}; int const *const *pp = _b ? &s.m_p : &s.m_q; fg_Need(*pp); } // B m_q is unproven
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void j4(int const *_pF, bool _b) { SP Arr[2] = {{&gc_X, _pF}, {&gc_X, _pF}}; SP *pS = _b ? &Arr[0] : &Arr[1]; fg_Need(_b ? pS->m_p : pS->m_q); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void j5(SP *_pA, SP *_pB, bool _b) { fg_Need((_b ? _pA : _pB)->m_q); } // B m_q plain
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void j6(int const *_pF, bool _b, bool _c) { int const *pL = _pF; int const *const *pp = _b ? &g_p : (_c ? &g_Plain : &pL); fg_Need(*pp); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void j7(int const *_pF, bool _b) { int const *pL = _pF; auto &r = _b ? g_p : pL; fg_Need(r); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void j8(int const *_pF, int _n) { int const *a = &gc_X, *b = &gc_X, *c = &gc_X, *d = &gc_X, *e = &gc_X, *f = &gc_X, *g = &gc_X, *h = _pF;
	int const **Arr[] = {&a, &b, &c, &d, &e, &f, &g, &h}; fg_Need(*Arr[_n]); } // B many places over the cap
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void j9(int const *_pF, int _n) { int const *a = &gc_X, *b = &gc_X, *c = &gc_X, *d = &gc_X, *e = &gc_X, *f = &gc_X, *g = &gc_X, *h = &gc_X, *i = &gc_X, *j = &gc_X, *k = &gc_X, *l = &gc_X, *m = &gc_X, *n = &gc_X, *o = &gc_X, *p = &gc_X, *q = &gc_X, *r = _pF;
	int const **pp = &a; switch (_n) { case 1: pp = &b; break; case 2: pp = &c; break; case 3: pp = &d; break; case 4: pp = &e; break; case 5: pp = &f; break; case 6: pp = &g; break; case 7: pp = &h; break; case 8: pp = &i; break; case 9: pp = &j; break; case 10: pp = &k; break; case 11: pp = &l; break; case 12: pp = &m; break; case 13: pp = &n; break; case 14: pp = &o; break; case 15: pp = &p; break; case 16: pp = &q; break; case 17: pp = &r; break; } fg_Need(*pp); } // B cap of targets
// CHECK-MESSAGES: :[[@LINE-1]]:463: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void j10(int const *_pF, int _n) { DMibStaticStorage int const *a = &gc_X; int const *b = _pF; int const *const *pp = &a; for (int i = 0; i < _n; ++i) pp = (i & 1) ? &a : &b; fg_Need(*pp); } // B loop join
// CHECK-MESSAGES: :[[@LINE-1]]:184: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// sink through a base-class subobject of an unknown object
void k1(int const *_pF) { fg_GetDer()->m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k2(int const *_pF) { static_cast<CBase *>(fg_GetDer())->m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k3(int const *_pF) { CBase &r = *fg_GetDer(); r.m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k4(int const *_pF) { fg_GetVDer()->m_vp = _pF; } // B virtual base
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_vp' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here m{{.*}}
void k5(int const *_pF) { CVBase *p = fg_GetVDer(); p->m_vp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_vp' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here m{{.*}}
void k6(int const *_pF) { CDer d; static_cast<CMid &>(d).m_p = _pF; fg_Need(d.m_p); } // B local
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k7(int const *_pF) { CDer *p = fg_GetDer(); (p + 1)->CBase::m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k8(int const *_pF) { auto pm = &CDer::m_i; (void)pm; CDer *p = fg_GetDer(); *&p->m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k9(int const *_pF) { CDer *p = fg_GetDer(); reinterpret_cast<CBase *>(reinterpret_cast<char *>(p) + 0)->m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k10(int const *_pF) { CDer *p = fg_GetDer(); CBase b; b.m_p = &gc_X; *static_cast<CBase *>(p) = b; static_cast<CBase *>(p)->m_p = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void k11(int const *_pF) { CDer *p = fg_GetDer(); CBase b; b.m_p = _pF; *static_cast<CBase *>(p) = b; } // B copy assignment of a base with an unproven member (b.m_p's own store reported)
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// hasItsValue across a suspension
TCFuture<int> h1(bool _b) { DMibStaticStorage int const *p; co_await fg_Wait(); if (_b) p = &gc_X; fg_Need(p); co_return 0; } // B p may be indeterminate
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is given no value, so it hold{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:108: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
TCFuture<int> h2(bool _b) { DMibStaticStorage int const *p; if (_b) { co_await fg_Wait(); p = &gc_X; } fg_Need(p); co_return 0; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is given no value, so it hold{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:112: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
TCFuture<int> h3(bool _b) { DMibStaticStorage int const *p; if (_b) p = &gc_X; co_await fg_Wait(); fg_Need(p); co_return 0; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is given no value, so it hold{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:108: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
TCFuture<int> h4(bool _b) { DMibStaticStorage int const *p; auto l = [&] { fg_Need(p); }; co_await fg_Wait(); if (_b) p = &gc_X; l(); co_return 0; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is given no value, so it hold{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:71: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:130: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
TCFuture<int> h5(bool _b) { struct { DMibStaticStorage int const *m_p; } s; co_await fg_Wait(); if (_b) s.m_p = &gc_X; fg_Need(s.m_p); co_return 0; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initi{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:128: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
TCFuture<int> h6(bool _b) { DMibStaticStorage int const *p; for (int i = 0; i < 2; ++i) { if (i) fg_Need(p); co_await fg_Wait(); p = &gc_X; } co_return 0; } // C first read after assignment? i=1 reads p assigned at i=0: C
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is given no value, so it hold{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
TCFuture<int> h7(bool _b) { DMibStaticStorage int const *p; for (int i = 0; i < 2; ++i) { co_await fg_Wait(); fg_Need(p); p = &gc_X; } co_return 0; } // B first iteration
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is given no value, so it hold{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:119: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
TCFuture<int> h8(bool _b) { DMibStaticStorage int const *p; int const *q = (co_await fg_Wait(), nullptr); if (_b) p = q; fg_Use(p); co_return 0; } // B read indeterminate
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is given no value, so it hold{{.*}}
