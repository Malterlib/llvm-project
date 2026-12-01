// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18b item 1 (CONTRACTS.md §2.5.0, the correction after the fifth audit): a local, a lifetime-extended
// temporary or a by-copy capture of a lambda called in place whose address is never taken is proven where it is read
// when every store into it anywhere in the function stores a proven value; the wrong variations are reported.
#include "malterlib-actor-phase.h"
// A local, a lifetime-extended temporary and a by-copy capture of a lambda called in place are proven when every store
// into them anywhere stores a proven value and their address is never taken (CONTRACTS.md §2.5.0, the correction after
// the fifth audit); each wrong variation is reported.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
void fg_Need(DMibStaticStorage int const *_p);
int fg_NeedI(DMibStaticStorage int const *_p);
void fg_Two(int, int);
void fg_Keep(TCFunction<void ()> _f);
void fg_TakeRef(int const *&_r);
void fg_Throw();
void c1() { int const *p = &gc_X; fg_Need(p); } // C
void c2() { int const *p = g_p; p = &gc_X; fg_Need(p); } // C
void c3(bool _b) { int const *p = nullptr; if (_b) p = g_p; fg_Need(p); } // C
void c4() { int const *const p = &gc_X; fg_Need(p); } // C
void c5() { int const *p = &gc_X; int const *q = p; fg_Need(q); } // C
void c6(int _n) { int const *p = &gc_X; int const *q = &gc_X; for (int i = 0; i < _n; ++i) { int const *t = p; p = q; q = t; } fg_Need(p); } // C a cycle
void c7() { int const *const &r = &gc_X; fg_Need(r); } // C an extended temporary
void c8() { int const *p = &gc_X; [p] { fg_Need(p); }(); } // C a by-copy capture of a lambda called in place
void w1() { int L = 0; int const *p = &gc_X; fg_Need(p); p = &L; } // B a store of something unproven after the read
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w2() { int L = 0; int const *p = &L; p = &gc_X; fg_Need(p); } // B before the read
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w3(int _n) { int L = 0; int const *p = &gc_X; for (int i = 0; i < _n; ++i) { fg_Need(p); p = &L; } } // B in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w4() { int L = 0; int const *p = &gc_X; if (false) p = &L; fg_Need(p); } // B? a constant-false branch: clang's CFG drops it, not judged (accepted kind)
bool fg_Never();
void w4b() { int L = 0; int const *p = &gc_X; if (fg_Never()) p = &L; fg_Need(p); } // B in a branch never taken at run time
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w5() { int L = 0; int const *p = &gc_X; fg_Two(fg_NeedI(p), (p = &L, 0)); } // B in a sibling operand
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w6() { int L = 0; int const *p = &gc_X; [&] { p = &L; }(); fg_Need(p); } // B in a lambda called in place
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w7() { int L = 0; int const *p = &gc_X; try { fg_Throw(); } catch (...) { p = &L; } fg_Need(p); } // B in a catch handler
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w8() { int const *p = &gc_X; fg_TakeRef(p); fg_Need(p); } // B the address taken
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w9() { int const *p = &gc_X; fg_Keep([&] { fg_Need(p); }); } // B captured by reference by a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w10() { int L = 0; int const *p = &gc_X; int const *&r = p; r = &L; fg_Need(p); } // B a store through a reference to it
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w11() { int const *p; fg_Need(p); p = &gc_X; } // B read before any store
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w12() { int L = 0; int const *p = &gc_X; int const *q = p; q = &L; fg_Need(q); } // B through another local
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w13() { int L = 0; int const *p = &gc_X; int const *q = p; p = q; q = &L; fg_Need(p); } // B a cycle something unproven enters
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w14() { int L = 0; int const *p = &gc_X; [p, &L]() mutable { p = &L; fg_Need(p); }(); } // B the capture's copy written
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w15() { int const *p = p; fg_Need(p); } // B read in its own initializer, before it has a value
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
