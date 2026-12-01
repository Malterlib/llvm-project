// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/p1.cpp, U1): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// P1: a value proven static through an exactly tracked local.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
void fg_Need(DMibStaticStorage int const *_p);
int fg_NeedI(DMibStaticStorage int const *_p);
void fg_Pair(int, int const *);
void fg_Pair2(int const *, int);
void fg_Mod(int const *&&_p);
void fg_ModC(int const *const &_p);
bool fg_B();
void fg_Throw();
TCFuture<int> fg_Wait();
// 1: argument evaluation order is unspecified: p may be assigned &L before fg_NeedI(p) reads it
void q1() { int L = 0; int const *p = &gc_X; fg_Pair(fg_NeedI(p), (p = &L, 0) ? nullptr : nullptr); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q1b() { int L = 0; int const *p = &gc_X; fg_Pair2((p = &L), fg_NeedI(p)); } // B (clang order: left to right here, but unspecified)
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 2: a const local read after its end, through a pointer that held its address
void q2() { int const *const *pp = nullptr; { int const *const p = &gc_X; pp = &p; } fg_Need(*pp); } // B (dead slot)
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q2b() { int const *const *pp = nullptr; for (int i = 0; i < 2; ++i) { if (i == 1) fg_Need(*pp); int const *const p = &gc_X; pp = &p; } } // B dead slot of the previous iteration
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 3: a recognised move's result given to a callee taking the rvalue reference: the callee may assign through it
void q3() { int L = 0; int const *p = &gc_X; fg_Mod(fg_Move(p)); fg_Need(p); (void)L; } // B? callee may write *&p = &its local? no: only static or stale; mark C? see below
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q3b() { int const *p = &gc_X; auto &&r = fg_Move(p); int L = 0; r = &L; fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q3c() { int const *p = &gc_X; int const *&&r = static_cast<int const *&&>(p); int L = 0; r = &L; fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 4: loop join
void q4(int _n) { int L = 0; int const *p = &gc_X; for (int i = 0; i < _n; ++i) { fg_Need(p); p = &L; } } // B
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q4b(int _n) { int L = 0; int const *p = &gc_X; while (_n--) { if (_n == 3) fg_Need(p); if (_n == 5) p = &L; } } // B
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q4c(int _n) { int L = 0; int const *p = &gc_X; do { fg_Need(p); p = &L; } while (--_n); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 5: catch handler sees the store made before the throw
void q5() { int L = 0; int const *p = &gc_X; try { p = &L; fg_Throw(); p = &gc_X; } catch (...) { fg_Need(p); } } // B
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q5b() { int L = 0; int const *p = &gc_X; try { fg_Throw(); } catch (...) { p = &L; } fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q5c() { int L = 0; int const *p = &gc_X; try { try { p = &L; fg_Throw(); } catch (int) { p = &gc_X; } } catch (...) { fg_Need(p); } } // B
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 6: a lambda stored in a local and called twice
void q6() { int L = 0; int const *p = &gc_X; auto l = [&] { fg_Need(p); p = &L; }; l(); l(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q6b(int _n) { int L = 0; int const *p = &gc_X; for (int i = 0; i < _n; ++i) [&] { fg_Need(p); p = &L; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 7: a simple struct with two members, one non-static
struct S2 { int const *a; int const *b; };
void q7() { int L = 0; S2 s{&gc_X, &L}; fg_Need(s.b); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q7b() { int L = 0; S2 s{&gc_X, &gc_X}; S2 t{&L, &L}; s = t; fg_Need(s.a); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q7c(bool _b) { int L = 0; S2 s{&gc_X, &gc_X}; S2 t{&gc_X, &L}; (_b ? s : t).a = &L; fg_Need(s.a); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q7d() { int L = 0; S2 s{&gc_X, &gc_X}; S2 &r = s; r.b = &L; fg_Need(s.b); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 8: arrays indexed by a variable or a large constant, and swapped subscripts
void q8(int _i) { int L = 0; int const *a[2] = {&gc_X, &gc_X}; a[_i] = &L; fg_Need(a[0]); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q8b() { int L = 0; int const *a[12] = {}; a[10] = &L; fg_Need(a[9]); } // C (a[9] is null) - FP ok
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q8c() { int L = 0; int const *a[12] = {}; a[10] = &L; fg_Need(a[10]); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q8d() { int L = 0; int const *a[2] = {&gc_X, &gc_X}; 1[a] = &L; fg_Need(a[1]); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q8e(int _i) { int L = 0; int const *a[2][2] = {{&gc_X, &gc_X}, {&gc_X, &gc_X}}; a[_i][1] = &L; fg_Need(a[1][1]); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q8f() { int L = 0; int const *a[2] = {&gc_X, &gc_X}; a[1 + 0 * fg_B()] = &L; fg_Need(a[1]); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q8g() { int L = 0; int const *a[2] = {&gc_X, &gc_X}; a[-1 + 2] = &L; fg_Need(a[1]); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q8h(unsigned char _c) { int L = 0; int const *a[300] = {}; a[_c] = &L; fg_Need(a[255]); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 9: goto backward, switch fallthrough
void q9() { int L = 0; int n = 0; int const *p = &gc_X; again: fg_Need(p); p = &L; if (++n < 2) goto again; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q9b(int _k) { int L = 0; int const *p = &gc_X; switch (_k) { case 0: p = &L; [[fallthrough]]; case 1: fg_Need(p); break; default: break; } } // B
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q9c(int _k) { int L = 0; int const *p = &gc_X; switch (_k) { case 0: p = &L; case 1: break; } fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 10: setjmp
extern "C" int setjmp(long *) __attribute__((returns_twice));
long g_Buf[48];
void q10() { int L = 0; int const *p = &gc_X; if (setjmp(g_Buf)) { fg_Need(p); return; } p = &L; fg_Throw(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
int fg_MySetjmp(long *) __attribute__((returns_twice));
void q10b() { int L = 0; int const *p = &gc_X; if (fg_MySetjmp(g_Buf)) { fg_Need(p); return; } p = &L; fg_Throw(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 11: inline asm with an output operand
void q11() { int const *p = &gc_X; asm volatile("" : "+r"(p)); fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q11b() { int const *p = &gc_X; asm volatile("" : "=m"(p)); fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 12: a closure stored, called later
void q12() { int L = 0; int const *p = &gc_X; auto l = [&] { p = &L; }; l(); fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q12b() { int L = 0; int const *p = &gc_X; [&] { auto m = [&] { p = &L; }; m(); }(); fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 13: statement expression and comma
void q13() { int L = 0; int const *p = &gc_X; fg_Need(({ p = &L; p; })); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q13b() { int L = 0; int const *p = &gc_X; int const *q = (p = &L, &gc_X); fg_Need(p); (void)q; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 14: a resume callback assigning the local
TCFuture<int> q14() { int L = 0; int const *p = &gc_X; auto G = co_await fg_OnResume([&]() -> CExceptionPointer { p = &L; return nullptr; }); co_await fg_Wait(); fg_Need(p); co_return 0; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:171: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 15: conditional of locals, one reassigned
void q15(bool _b) { int L = 0; int const *p = &gc_X; int const *q = &gc_X; (_b ? p : q) = &L; fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 16: ternary assigning through a reference local bound conditionally
void q16(bool _b) { int L = 0; int const *p = &gc_X; int const *q = &gc_X; int const *&r = _b ? p : q; r = &L; fg_Need(q); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 17: the result of a lambda called in place that is a reference to the local
void q17() { int L = 0; int const *p = &gc_X; [&]() -> int const *& { return p; }() = &L; fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 18: a by-value parameter reassigned inside an in-place lambda's parameter by reference
void q18() { int L = 0; int const *p = &gc_X; [&](int const *&_r) { _r = &L; }(p); fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 19: compound initialization reading itself
void q19() { int L = 0; int const *p = &gc_X; int const *a[2] = {p, (p = &L)}; fg_Need(a[1]); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// 20: post-increment
void q20() { static int const s_A[2] = {1, 2}; int L[2] = {}; int const *p = s_A; p = L; p++; fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q20b() { static int const s_A[2] = {1, 2}; int const *p = s_A; p++; fg_Need(p); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
