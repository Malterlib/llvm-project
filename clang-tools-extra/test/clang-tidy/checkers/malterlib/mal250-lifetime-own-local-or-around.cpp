// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// R251: which locals a closure that a holder is given converted leaves for: those that are declared directly in the body that is read, the function's or that of a
// closure that isn't called where it is written. For the others the order of the ends decides.
// (what the programs share)
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
#ifndef DMibSharedPart
#define DMibSharedPart [[clang::annotate("malterlib-shared-part")]]
#define DMibEntryView [[clang::annotate("malterlib-entry-view")]]
#endif
#ifndef DMibKeepsCopyOfArgument
#define DMibKeepsCopyOfArgument
#endif
#include "malterlib-runs-in-place.h"
#define K DMibKeepsArgument
struct CLock { CLock(); CLock(CLock const &); ~CLock(); void f_Use() const; int m_n; };  inline void const *g_pV;
struct CFn { CFn(); template <typename F> CFn(K F const &_f) : m_p(new F(_f)) {} CFn(CFn const &); CFn &operator = (CFn const &); ~CFn(); void operator () () const; void *m_p; }; inline CFn g_f;
struct B0 { void *m_p; void f_Set(K CFn const &_f); };
template <typename F> void fg_InPl(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
#define P g_pV = &L;
void a01() { CLock L; P } // W plain
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a02() { [&] { CLock L; P }(); } // W on the spot
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a03() { auto l = [&] { CLock L; P }; l(); } // W named, called
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a04() { auto l = [&] { CLock L; P }; } // W named, not called
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a05() { fg_InPl([&] { CLock L; P }); } // W in place parameter
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a06() { g_f = CFn([] { CLock L; P }); } // W leaves
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a07() { auto l = [&] { CLock L; P }; l(); l(); } // W named, twice
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a08() { auto l = [&](auto x) { CLock L; P }; l(1); } // W generic
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a09() { [&](int x) { CLock L; P }(1); } // W on the spot, a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a10() { [] { CLock L; P }(); } // W no capture
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a11() { int n = 0; [&] { CLock L; P ++n; }(); } // W a capture
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a12() { auto l = [&] { auto k = [&] { CLock L; P }; k(); }; l(); } // W two deep, named
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a13() { auto l = [&] { [&] { CLock L; P }(); }; l(); } // W spot in named
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a14() { [&] { auto k = [&] { CLock L; P }; k(); }(); } // W named in spot
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b01() { CLock L; B0 B; B.f_Set([&] { L.f_Use(); }); } // W known false until 7.2.1g: plain
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b02() { [&] { CLock L; B0 B; B.f_Set([&] { L.f_Use(); }); }(); } // C on the spot
void b03() { auto l = [&] { CLock L; B0 B; B.f_Set([&] { L.f_Use(); }); }; l(); } // W known false until 7.2.1g: named
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b04() { fg_InPl([&] { CLock L; B0 B; B.f_Set([&] { L.f_Use(); }); }); } // W known false until 7.2.1g: in place parameter
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b05() { CLock L; auto l = [&] { B0 B; B.f_Set([&] { L.f_Use(); }); }; l(); } // C outer captured
void b06() { CLock L; B0 B; auto l = [&] { B.f_Set([&] { L.f_Use(); }); }; l(); } // C both outer
void b07() { CLock L; [&] { B0 B; B.f_Set([&] { L.f_Use(); }); }(); } // W known false until 7.2.1g: outer captured, spot
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b08() { CLock L; B0 B; [&] { B.f_Set([&] { L.f_Use(); }); }(); } // W known false until 7.2.1g: both outer, spot
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b09() { CLock L; auto l = [L] { B0 B; B.f_Set([&] { L.f_Use(); }); }; l(); } // C the closure's copy
void b10() { CLock L; auto l = [&](CLock x) { B0 B; B.f_Set([&] { x.f_Use(); }); }; l(L); } // W known false until 7.2.1g: its parameter
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'x' ends with its scope, but a view of it (its address, a re{{.*}}
void b11() { auto l = [&] { CLock L; [&] { B0 B; B.f_Set([&] { L.f_Use(); }); }(); }; l(); } // W known false until 7.2.1g: local of a named, given in a spot
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b12() { [&] { CLock L; auto l = [&] { B0 B; B.f_Set([&] { L.f_Use(); }); }; l(); }(); } // C local of a spot, given in a named
void b13() { g_f = CFn([] { CLock L; B0 B; B.f_Set([&] { L.f_Use(); }); }); } // W known false until 7.2.1g: in one that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
