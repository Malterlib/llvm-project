// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// Assignment 19 item 2 (CONTRACTS.md §2.5.0, after the sixth audit, F2): a local reference bound to a place is that
// place in every root. A lambda, a local class, a block or a coroutine lambda that uses such a reference without
// capturing it (it is usable in constant expressions: not an odr-use) writes and reads that place: a write through it
// is a sink of the slot, a read gives what the slot's declaration says. The sixth audit's k2b and k2c.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
void fg_Need(DMibStaticStorage int const *_p);
struct CS { DMibStaticStorage int const *m_p = nullptr; };
CS g_S;
void fg_Keep(TCFunction<void ()> _f);
template <typename F> void fg_Call(F &&_f) { _f(); }
void fg_Store(void (*)());
int const *(*g_pfStash)();
void r01() { int L = 0; int const *&r = g_p; auto l = [&] { r = &L; }; l(); } // B (k30)
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void r02() { int L = 0; int const *&r = g_p; auto l = [&r, &L] { r = &L; }; l(); } // B explicit capture
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what {{.*}}
void r03() { int L = 0; int const *&r = g_p; fg_Call([&] { r = &L; }); } // B given to a call
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void r04() { int L = 0; int const *&r = g_p; fg_Keep([&] { r = &L; }); } // B kept
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void r05() { int L = 0; int const *&r = g_S.m_p; auto l = [&] { r = &L; }; l(); } // B member of a global
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void r06(CS &_s) { int L = 0; int const *&r = _s.m_p; auto l = [&] { r = &L; }; l(); } // B member of a parameter's referent
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what {{.*}}
void r07() { int L = 0; CS s; int const *&r = s.m_p; auto l = [&] { r = &L; }; l(); fg_Need(s.m_p); } // B member of a local
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:73: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what {{.*}}
void r08() { int L = 0; int const *&r = g_p; auto l = [&] { int const **pp = &r; *pp = &L; }; l(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void r09() { int const *&r = g_p; auto l = [&] { return &r; }; *l() = nullptr; } // view returned (null, fine) - formation
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void r10() { int L = 0; auto l = [&] { g_p = &L; }; l(); } // B control: global named in the closure (its own root)
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void r11() { int L = 0; int const *&r = g_p; auto l = [&] { fg_Need(r); }; l(); (void)L; } // C only read
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void r12() { int L = 0; int const *&r = g_p; auto l = [&r] { return &r; }; *l() = &L; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what {{.*}}
void r13() { int L = 0; int const *&r = g_p; auto l = [&]() mutable { r = &L; }; l(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void r14() { int L = 0; int const *&r = g_p; auto l = [&] { [&] { r = &L; }(); }; l(); } // B nested
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void r15() { int L = 0; int const *&r = g_p; auto l = [&] { [&]() { auto m = [&] { r = &L; }; m(); }(); }; l(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:88: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void r16() { int const *&r = g_p; static int s = 0; auto l = [&] { r = &s; }; l(); } // C (static)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void r17() { int L = 0; int const *&r = g_p; int const *&r2 = r; auto l = [&] { r2 = &L; }; l(); } // B folded twice
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void r18() { int L = 0; auto &&r = g_p; auto l = [&] { r = &L; }; l(); } // B auto &&
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void r19() { int L = 0; int const *&r = g_p; struct Loc { }; auto l = [&]<typename T>(T) { r = &L; }; l(0); } // B generic
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:96: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
int const *&g_r2 = g_p; // namespace-scope reference to the slot
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
struct CH { static int const *&ms_r; };
int const *&CH::ms_r = g_p;
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void t01() { int L = 0; g_r2 = &L; } // through a namespace-scope reference: reported where it is bound, above
void t02() { int L = 0; CH::ms_r = &L; } // a static member reference: reported where it is bound, above
void t03(int *_pL) { int const *&r = g_p; struct Loc { static void f(int const *_q) { r = _q; } }; Loc::f(_pL); } // B local class uses the enclosing reference
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:91: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void t04() { int L = 0; constexpr int const *&r = g_p; auto l = [&] { r = &L; }; l(); } // B constexpr reference
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void t05() { int L = 0; static int const *&r = g_p; auto l = [&] { r = &L; }; l(); } // B static local reference
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void t06() { int L = 0; int const *const &cr = g_p; auto l = [&] { const_cast<int const *&>(cr) = &L; }; l(); } // B const reference folded, const_cast inside closure
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void t07(int const *_pF) { int const *&r = g_p; auto l = [_pF] { r = _pF; }; l(); } // B by-copy default? (r not captured at all)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void t08(int const *_pF) { int const *&r = g_p; auto l = [=]() mutable { r = _pF; }; l(); } // C? [=] mutable: r captured by copy (the copy written)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void t09(int const *_pF) { int const *&r = g_p; auto l = [_pF] { int const **pp = &r; *pp = _pF; }; l(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
TCFuture<int> t10(int const *_pF) { int const *&r = g_p; auto l = [_pF]() -> TCFuture<int> { r = _pF; co_return 0; }; co_await l(); co_return 0; } // B coroutine lambda
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:98: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void t11(int const *_pF) { int const *&r = g_p; ^{ r = _pF; }(); } // block
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:56: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void c14() { int const *const &r = g_p; auto l = [&] { fg_Need(r); }; l(); } // C a const reference to the slot read in a closure (real6 C14)
void c15() { int const *const &r = g_p; struct Loc { static void f() { fg_Need(r); } }; Loc::f(); } // C read by a local class
int const *g_q = &gc_X;
void w16() { int const *const &r = g_q; auto l = [&] { fg_Need(r); }; l(); } // B an unannotated slot read in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
