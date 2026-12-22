// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A local holder that is given the closure in its own initializer, in every spelling of one. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
struct CX { CV m_V; CX(int _n) : m_V([&] { (void)_n; }) {} }; // W a member made with a view of the constructor's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_n' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an obje{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it{{.*}}
struct CDef { CD const &m_r; CFo m_f = [&] { (void)m_r; }; }; inline CFo g_f2;
void i01() { CD L; CP P{.m_f = F}; g_P = P; } // W an aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i02() { CD L; CP2 P{{F, 1}, 2}; g_P2 = P; } // W nested
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i03() { CD L; CP2 P{{F, 1}, 2}; g_f = P.m_P.m_f; } // W a part of it
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i04() { CD L; CFo a[2] = {F, F}; g_f = a[1]; } // W an array
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i05() { CD L; auto p = new CV(F); g_pV = p; } // W new, the pointer leaves
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:47: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void i06() { CD L; auto p = new CV(F); g_V = *p; } // W new, the content
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void i07() { CD L; g_pV = new CV(F); } // W new, directly
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
CV i08() { CD L; return CV(F); } // W returned prvalue
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
CV i09() { CD L; return {F}; } // W braces
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
CP i10() { CD L; return CP{F, 1}; } // W aggregate prvalue
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
CP i11() { CD L; return {.m_f = F}; } // W designated
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i12() { CD L; g_V = CV(F); } // W assigned prvalue
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i13() { CD L; throw CV(F); } // W thrown prvalue
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void i14() { CD L; CV const &r = CV(F); g_V = r; } // W an extended temporary
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i15() { CD L; auto &&r = CV(F); g_f = r.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i16() { CD L; CV C = g_b ? CV(F) : CV(); g_V = C; } // W a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i17() { CD L; if (CV C(F); g_b) g_V = C; } // W if with an initializer
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i18() { CD L; for (CV C(F); g_b;) g_V = C; } // W for
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i19() { CD L; auto l = F; CV C(static_cast<decltype(l) &&>(l)); g_V = C; } // W a named one
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i20() { CD L; CV C(F), E = C; g_V = E; } // W the same declaration
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i21() { CD L; auto [f, n] = CP{F, 1}; g_f = f; } // W a binding
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i22() { CD L; auto l = [h = CV(F)] { (void)h; }; g_f = l; } // W an init capture that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void i23() { CD L; static CV C(F); } // W a static
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:32: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void i24() { CD L; CV C(F); auto &r = C; g_V = r; } // W another name
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i25() { CD L; CV C(F); C.f_ForEach([](CFo &f) { g_f = f; }); } // W a visitor
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i26() { CD L; CV C(F); auto l = [&] { g_V = C; }; l(); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i27() { CD L; CV C(F); fg_Take(static_cast<CV &&>(C)); } // W moved on
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
TCFuture<CV> i28() { CD L; CV C(F); co_return C; } // W co_return
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i29(CV &_o) { CD L; CV C(F); _o = C; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i30() { CD L; CV C((g_b ? CFo(F) : CFo())); g_V = C; } // W a conditional argument
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i31() { CD L; CP P; P = CP{F, 1}; g_P = P; } // W assigned
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i32() { CD L; l0: { CV C(F); if (g_b) { g_V = C; goto l0; } } } // W a goto
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i33() { CD L; CV C(F); switch (g_n) { case 1: g_V = C; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void i34() { CD L; CDef A{L}; g_f2 = A.m_f; } // C not seen: a default member initializer
void i35() { CX x(1); (void)x; } // the report stands at CX
void c01() { CD L; CV C(F); C.f_Run(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c02() { CD L; CP P{F, 1}; P.m_f(); g_n = P.m_n; } // W known false, as before the walk:
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c03() { CD L; CV C(F); C = CV(); } // C replaced, never read out
void c04() { CD L; CV C(F); C.f_ForEach([](CFo &f) { f(); }); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c05() { CD L; CV(F).f_Run(); } // W known false, as before the walk: a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c06() { CD L; auto p = new CV(F); delete p; } // W known false, as before the walk: a new one that is deleted
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void c07() { CD L; for (int i = 0; i < 2; ++i) { CV C(F); C.f_Run(); } } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c08() { CD L; CV C(F); CV E(C); E.f_Run(); } // W known false, as before the walk: a copy that stays
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c09() { CD L; CV const &r = CV(F); (void)r.m_n; } // W known false, as before the walk:
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c10() { CD L; if (CV C(F); g_b) C.f_Run(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c11() { CD L; CFo a[2] = {F, F}; a[0](); } // W known false, as before the walk:
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c12() { CD L; CV C = CV(F); C.f_Run(); } // W known false, as before the walk:
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
