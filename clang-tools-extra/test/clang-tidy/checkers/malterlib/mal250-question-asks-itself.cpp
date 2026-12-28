// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,ON %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 60 clang-tidy %s '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -fblocks -I %S/Inputs; echo status \$?" 2>&1 | FileCheck %s --check-prefix=ENDS
// ENDS: warning: 'a0' is declared to return what is reachable
// ENDS: status 0

// A question about what a pointer, a reference or a temporary holds can come back to itself: a pointer that is stored through itself in a loop, a
// reference that is bound to what is made of it. Asked again before it is answered, it proves nothing (it went on without end, and the check with
// it). W: reported: what is given back can be a local, or was read before it was made; C: the same with what is a source's. (With
// KeptConstParameters a store through q of q itself is reported too, where q can be a local or the source's: not told that it is the same one.)
#include "malterlib-actor-phase.h"
#define PART DMibReturnsPart()
#define EITHER DMibReturnsPartOrStatic()
#define REACH DMibReturnsReachable()
#define KEEPS DMibKeepsArgument
extern bool g_b;
struct CK { int m_n; }; struct CH { CH *m_pN; CK m_K; CK *m_pK; }; CH *fg_RP(REACH CH *_h); CH *fg_c(REACH CH *const &_p); template <typename F> void fg_Now([[clang::annotate("malterlib-runs-given-function-in-place")]] F &&_f) { _f(); }
struct CS { int m_n; }; struct CV { CS *m_p; CV(KEEPS CS &_s); CV(CV const &) = default; }; struct CW { CS *m_p; CV m_v; CW(KEEPS CV const &_v); CW(CW const &) = default; };
CV fg_V(PART CS &_s); CV fg_VV(PART CV const &_v); CV fg_E(EITHER CV const &_v); CV fg_VV2(PART CV const &_a, PART CV const &_b);
// What a store is made into, by the pointer that is stored or that the store gives.
CH *a0(REACH CH &_h) { CH h2; CH h0; CH *p = &h0; CH *q = &_h; for (; p; p = p->m_pN) { while (g_b) { if (g_b) { (*q).m_pK = &(*q).m_K; q = &h2; } } } return q; } // W q can point to h2
// CHECK-MESSAGES-ON: :[[@LINE-1]]:126: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:159: warning: 'a0' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through me{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:159: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it only in what ends no later than 'h2'
CH *a1(REACH CH &_h) { CH *q = &_h; while (g_b) { q->m_pK = &q->m_K; q = q->m_pN; } return q; } // C
CH *a2(REACH CH &_h) { CH h2; CH *q = &_h; while (g_b) { q->m_pN = q; q = &h2; } return q; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:68: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:89: warning: 'a2' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through me{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:89: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it only in what ends no later than 'h2'
CH *a3(REACH CH &_h) { CH *q = &_h; while (g_b) { q->m_pN = q; q = q->m_pN; } return q; } // C
CH *a4(REACH CH &_h) { CH h2; CH *p = &_h; CH *q = &h2; while (g_b) { q->m_pN = p; p->m_pN = q; p = q->m_pN; q = p->m_pN; } return q; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:81: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:94: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:132: warning: 'a4' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through me{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:132: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it only in what ends no later than 'h2'
CH *a5(REACH CH &_h, CH *_pNew) { CH *q = _pNew; _h.m_pN = q; while (g_b) { q->m_pK = &q->m_K; } return q; } // C put into it first
CH *a6(REACH CH &_h) { CH h2; CH *q = &_h; while (g_b) { fg_RP(q)->m_pN = q; q = &h2; } return q; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:75: warning: 'h2' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forward) is kept here (stored where it can be read afte{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:96: warning: 'a6' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through me{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:96: warning: 'h2' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forward) is returned here; keep that result only in loc{{.*}}
CK *a7(REACH CH &_h) { CH h2; CH *q = &_h; while (g_b) { q->m_pK = &q->m_K; q = &h2; } return q->m_pK; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:68: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:95: warning: 'a7' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through me{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:95: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it only in what ends no later than 'h2'
CH *a8(REACH CH &_h) { CH h2; CH *p0 = &_h; CH *p1 = &_h; CH *p2 = &_h; CH *p3 = &_h; CH *p4 = &_h; CH *p5 = &_h; while (g_b) { p0->m_pN = p0; p0->m_pN = p1; p0->m_pN = p2; p0->m_pN = p3; p0->m_pN = p4; p0->m_pN = p5; p0 = g_b ? &h2 : p1->m_pN; p1->m_pN = p0; p1->m_pN = p1; p1->m_pN = p2; p1->m_pN = p3; p1->m_pN = p4; p1->m_pN = p5; p1 = g_b ? &h2 : p2->m_pN; p2->m_pN = p0; p2->m_pN = p1; p2->m_pN = p2; p2->m_pN = p3; p2->m_pN = p4; p2->m_pN = p5; p2 = g_b ? &h2 : p3->m_pN; p3->m_pN = p0; p3->m_pN = p1; p3->m_pN = p2; p3->m_pN = p3; p3->m_pN = p4; p3->m_pN = p5; p3 = g_b ? &h2 : p4->m_pN; p4->m_pN = p0; p4->m_pN = p1; p4->m_pN = p2; p4->m_pN = p3; p4->m_pN = p4; p4->m_pN = p5; p4 = g_b ? &h2 : p5->m_pN; p5->m_pN = p0; p5->m_pN = p1; p5->m_pN = p2; p5->m_pN = p3; p5->m_pN = p4; p5->m_pN = p5; p5 = g_b ? &h2 : p0->m_pN; } return p0; } // W each asks all others: once, not on each way
// CHECK-MESSAGES-ON: :[[@LINE-1]]:140: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:155: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:170: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:185: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-5]]:200: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-6]]:215: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-7]]:257: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-8]]:272: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-9]]:287: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-10]]:302: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-11]]:317: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-12]]:332: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-13]]:374: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-14]]:389: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-15]]:404: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-16]]:419: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-17]]:434: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-18]]:449: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-19]]:491: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-20]]:506: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-21]]:521: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-22]]:536: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-23]]:551: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-24]]:566: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-25]]:608: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-26]]:623: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-27]]:638: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-28]]:653: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-29]]:668: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-30]]:683: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-31]]:725: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-32]]:740: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-33]]:755: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-34]]:770: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-35]]:785: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-36]]:800: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'h2' ends, or captured by a c{{.*}}
// CHECK-MESSAGES: :[[@LINE-37]]:840: warning: 'a8' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through me{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-38]]:840: warning: 'h2' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it only in what ends no later than 'h2'
// All that is reached is proven, whatever else is asked on the way and in which order (r is none of it; _z isn't reached).
struct CR { CR *m_pN; CR *m_pM; }; CR *fg_2(REACH CR *_a, REACH CR *_b);
CR *a9(REACH CR &_h, CR *_p, CR *_q, CR *_z, CR *_w, CR *_w2) { CR *s = _w2; CR *r = _w; fg_2(_p, _z)->m_pN = _w; _q->m_pM = _p; _h.m_pN = _p; _p->m_pN = _q; _q->m_pN = _w2; return s; } // C
CR *a10(REACH CR &_h, CR *_p, CR *_q, CR *_z, CR *_w, CR *_w2) { CR *r = _w; CR *s = _w2; fg_2(_z, _p)->m_pN = _w; _q->m_pN = _w2; _h.m_pN = _p; _q->m_pM = _p; _p->m_pN = _q; return s; } // C
CR *a11(REACH CR &_h, CR *_p, CR *_q, CR *_z, CR *_w, CR *_w2) { CR *s = _w2; CR *r = _w; fg_2(_p, _z)->m_pN = _w; _q->m_pM = _p; _h.m_pN = _z; _p->m_pN = _q; _q->m_pN = _w2; return s; } // W _p isn't reached
// CHECK-MESSAGES: :[[@LINE-1]]:183: warning: 'a11' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through m{{.*}}
// What a temporary is copied from.
CV b0(PART CS &_s) { CV const &v = CV(static_cast<CV const &>(CV(v))); return v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'b0' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on){{.*}}
CV b1(PART CS &_s) { CV const &v = CV(static_cast<CV const &>(CV(_s))); return v; } // C
CW b2(PART CS &_s) { CV const &v = CV(v); return CW(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'b2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on){{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:53: warning: the temporary 'v' is bound to ends with 'v', but a view of it is returned here; keep it only in what ends no later, or give what is kept a variable of its own
CW b3(PART CS &_s) { CV const &v = CV(_s); return CW(v); } // W it keeps a view of v, which ends
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'b3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on){{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:54: warning: the temporary 'v' is bound to ends with 'v', but a view of it is returned here; keep it only in what ends no later, or give what is kept a variable of its own
CV b4(EITHER CS &_s) { CV const &v = CV(static_cast<CV const &>(CV(v))); return v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'b4' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be neither; return only null, what it names (the paramet{{.*}}
CV b5(REACH CS &_s) { CV const &v = CV(static_cast<CV const &>(CV(v))); return v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'b5' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through me{{.*}}
// What a call makes of it.
CV c0(PART CS &_s) { CV const &v = fg_VV(v); return v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'c0' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on){{.*}}
CV c1(PART CS &_s) { CV const &v = fg_VV(fg_V(_s)); return v; } // W a part of the temporary, which ends
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'c1' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on){{.*}}
CV c2(PART CS &_s) { CV v = fg_VV(v); return v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'c2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the parameter declared so, or the object it is called on){{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:46: warning: 'v' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forward) is returned here; keep that result only in loca{{.*}}
CV c4(EITHER CS &_s) { CV const &v = fg_E(v); return v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'c4' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be neither; return only null, what it names (the paramet{{.*}}
CV c5(PART CV const &_v) { CV const &v = fg_VV(_v); return v; } // C
CV c6(PART CV const &_v) { CV const &v = fg_VV2(_v, _v); CV const &w = fg_VV2(v, v); return fg_VV2(w, w); } // C given the last twice, each time (each is asked once)
// What a const local pointer holds, given to a call by reference.
CH *e0(REACH CH &_h) { CH *const p = fg_c(p); return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'e0' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through me{{.*}}
CH *e1(REACH CH &_h) { CH *const p = g_b ? fg_c(p) : &_h; return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'e1' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through me{{.*}}
CH *e2(REACH CH &_h) { CH *const p = &_h; CH *const q = fg_c(p); CH *const r = fg_c(q); return fg_c(r); } // C
CH *e3(REACH CH &_h) { CH *const p = [&] { return fg_c(p); }(); return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'e3' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through me{{.*}}
CH *e4(REACH CH &_h) { CH *const p = static_cast<CH *>(fg_c(p)); return fg_c(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'e4' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through me{{.*}}
CH *e5(REACH CH &_h) { CH *const p = fg_c(p); return &_h; } // C it isn't given back
// The elements of a collection of entries.
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
template <typename T> struct TCPool { T *f_GetFirst(); };
template <typename T> struct TCVec { using value_type = T; TCVec(); TCVec(TCVec const &); TCVec &operator = (TCVec const &); void f_Insert(T const &_v); T *begin(); T *end(); };
using CEntries = TCVec<CEntry *>;
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntries mp_Entries;
	void d0() { CEntries const &v = CEntries(v); mp_Entries = v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_Entries' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an entry of 'mp_Pool', or null
	void d1() { CEntries const &v = CEntries(static_cast<CEntries const &>(CEntries(v))); mp_Entries = v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'mp_Entries' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one; give it only an entry of 'mp_Pool', or null
	void d2() { CEntries const &v = CEntries(); mp_Entries = v; } // C
	void d3() { mp_Entries = CEntries(static_cast<CEntries const &>(CEntries())); } // C
	void d4() { CEntries const &v = CEntries(mp_Entries); mp_Entries = v; } // C
};
