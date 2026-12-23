// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// R251 (b): a holder in, or given in, a closure in place: reported unless everything that holds the closure ends before what it refers to.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
#define K DMibKeepsArgument
#define KC [[clang::annotate("malterlib-keeps-copy-of-argument")]]
struct CLock { CLock(); CLock(CLock const &); ~CLock(); void f_Use() const; int m_n; }; extern bool g_b;
struct CFn { CFn(); template <typename F> CFn(K F const &_f) : m_p(new F(_f)) {} CFn(K KC CFn const &); CFn &operator = (K KC CFn const &); ~CFn(); void operator () () const; void *m_p; }; inline CFn g_f;
struct B0 { void *m_p; void f_Set(K CFn const &_f); template <typename F> void f_It(K F &&_f) { (void)sizeof(_f); } template <typename F> void f_Cp(KC F &&_f) { (void)sizeof(_f); } template <typename F> void f_To(K CFn &_t, KC F &&_f) { (void)sizeof(_f); } template <typename F> void f_N(K int _n, KC F &&_f) { (void)sizeof(_f); } }; inline B0 g_B;
struct BU : B0 { BU(); BU(BU const &); BU &operator = (BU const &); };
template <typename F> void fg_InPl(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
#define USE [&] { L.f_Use(); }
// the holder ends after what is captured: wrong
void w01() { [&] { B0 B; CLock L; B.f_Set(USE); }(); } // W on the spot
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w02() { B0 B; auto l = [&] { CLock L; B.f_Set(USE); }; l(); } // W named, an outer holder
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'L' ends with its scope, but what refers to it is kept here in 'B', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep it only in what ends{{.*}}
void w03() { B0 B; [&] { CLock L; B.f_Cp(USE); }(); } // W a copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w04() { B0 B; auto l = [&](CLock L) { B.f_Set(USE); }; l(CLock()); } // W a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'L' ends with its scope, but what refers to it is kept here in 'B', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep it only in what ends{{.*}}
void w05() { [&] { CLock L; g_B.f_Set(USE); }(); } // W a global holder
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'L' ends with its scope, but what is kept here refers to it {{.*}}
void w06() { CLock L; [&] { static B0 B; B.f_Set(USE); }(); } // W a static holder
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'L' ends with its scope, but what is kept here refers to it {{.*}}
void w07() { [&] { CLock L; B0 B; B.f_Set(USE); g_B = B; }(); } // W copied out after
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'L' ends with its scope, but what is kept here refers to it {{.*}}
void w08() { auto l = [&] { CLock L; BU B; B.f_Set(USE); BU C; C = B; }; l(); } // W undeclared assignment
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w09() { [&] { CLock L; B0 B; B.f_To(g_f, USE); }(); } // W beside a global
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w10() { CLock L; auto l = [&] { B0 B; B.f_To(g_f, USE); }; l(); } // W beside a global, outer
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w11() { CFn f; [&] { CLock L; B0 B; B.f_To(f, USE); }(); } // W beside a longer local
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w12(CFn &_f) { CLock L; auto l = [&] { B0 B; B.f_To(_f, USE); }; l(); } // W beside a parameter's
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w13() { [&] { CLock L; B0 B; auto F = USE; g_B.f_Set(F); }(); } // W named, a global
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'L' ends with its scope, but what is kept here refers to it {{.*}}
void w14() { [&] { B0 B; CLock L; auto F = USE; B.f_Set(F); }(); } // W named, a longer holder
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w15() { [&] { CLock L; auto F = USE; B0 B; B.f_To(g_f, F); }(); } // W named, beside a global
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w16() { B0 B; auto l = [&] { CLock L; auto k = [&] { B.f_Set(USE); }; k(); }; l(); } // W two deep
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:67: warning: 'L' ends with its scope, but what refers to it is kept here {{.*}}
void w17() { [&] { CLock L; auto g = [&] { L.f_Use(); }; B0 B; B.f_Set([&] { g(); }); g_B = B; }(); } // W by a named one
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:73: warning: 'g' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:93: warning: 'g' ends with its scope, but what is kept here refers to it {{.*}}
void w18() { [&] { B0 B; CLock L; auto g = [&] { L.f_Use(); }; B.f_Set([&] { g(); }); }(); } // W by a named one, a longer holder
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:73: warning: 'g' ends with its scope, but a view of it (its address, a re{{.*}}
void w19() { [&] { CLock L; B0 B; B.f_Set(USE); return B; }(); } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w20() { CLock *p; [&] { CLock L; p = &L; B0 B; B.f_Set([&, p] { p->f_Use(); }); }(); } // W only the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what refers to it is kept here {{.*}}
// the holder ends first: right, and silent on the pushed head
void c01() { [&] { CLock L; B0 B; B.f_Set(USE); }(); } // C
void c02() { CLock L; auto l = [&] { B0 B; B.f_Set(USE); }; l(); } // C
void c03() { CLock L; B0 B; auto l = [&] { B.f_Cp(USE); }; l(); } // C
void c04() { [&] { CLock L; auto F = USE; B0 B; B.f_Set(F); }(); } // C named
void c05() { CLock L; auto l = [&] { auto F = USE; B0 B; B.f_Cp(F); }; l(); } // C named, a copy
void c06() { [&] { CLock L; CFn f; B0 B; B.f_To(f, USE); }(); } // C beside a local
void c07() { [&] { CLock L; B0 B; B.f_N(1, USE); }(); } // C beside a number
void c08() { [&] { CLock L; B0 B; auto g = [&] { L.f_Use(); }; B.f_It([&] { g(); }); }(); } // W g ends first
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: 'g' ends with its scope, but a view of it (its address, a re{{.*}}
void c09() { [&] { CLock L; auto g = [&] { L.f_Use(); }; B0 B; B.f_Set([&] { g(); }); }(); } // C by a named one
void c10() { CLock L; [&] { [&] { B0 B; B.f_Set(USE); }(); }(); } // W known false until 7.2.1g: an own local (R248)
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c11() { auto l = [&] { [&] { CLock L; B0 B; B.f_Set(USE); }(); }; l(); } // C spot in named
void c12() { auto l = [&] { CLock L; auto F = USE; CFn f; B0 B; B.f_To(f, F); }; l(); } // W known false until 7.2.1g: an own local (R248)
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
