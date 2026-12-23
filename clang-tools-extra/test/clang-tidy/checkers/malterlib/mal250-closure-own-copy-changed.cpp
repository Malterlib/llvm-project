// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A closure that isn't lowered changes its own copy of a pointer: that is no change of the pointer around it. d: in a function, r: in a closure that is run in place, k: in a named one. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
struct CObj { int f_Get() const; int m_n; }; extern bool g_b; inline CObj g_O; inline CObj *g_p; inline CObj *g_q; using FF = NMib::NFunction::TCFunction<void ()>;
template <typename F> void fg_InPl(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } template <typename F> void fg_Cl(DMibRunsGivenFunctionInPlace F &&_f) { _f(); _f(); } void fg_Look(CObj const *_p);
void later_runner_d() { CObj T; CObj *q = nullptr; CObj S; CObj *p = &T; auto l = [p, &S]() mutable { p = &S; return p; }; fg_Cl(l); q = p; fg_Look(q); } // C
void read_runner_d() { CObj T; { CObj *q = nullptr; { CObj S; CObj *p = &T; auto l = [p, &S]() mutable { p = &S; return p; }; fg_Cl(l); auto r = [&] { q = p; }; r(); } fg_Look(q); } } // C
void read_runner_r() { fg_InPl([&] { CObj T; { CObj *q = nullptr; { CObj S; CObj *p = &T; auto l = [p, &S]() mutable { p = &S; return p; }; fg_Cl(l); auto r = [&] { q = p; }; r(); } fg_Look(q); } }); } // C
void read_runner_k() { auto o = [&] { CObj T; { CObj *q = nullptr; { CObj S; CObj *p = &T; auto l = [p, &S]() mutable { p = &S; return p; }; fg_Cl(l); auto r = [&] { q = p; }; r(); } fg_Look(q); } }; o(); } // C
void read_never_d() { CObj T; { CObj *q = nullptr; { CObj S; CObj *p = &T; auto l = [p, &S]() mutable { p = &S; return p; }; auto r = [&] { q = p; }; r(); } fg_Look(q); } } // C
void read_never_r() { fg_InPl([&] { CObj T; { CObj *q = nullptr; { CObj S; CObj *p = &T; auto l = [p, &S]() mutable { p = &S; return p; }; auto r = [&] { q = p; }; r(); } fg_Look(q); } }); } // C
void read_never_k() { auto o = [&] { CObj T; { CObj *q = nullptr; { CObj S; CObj *p = &T; auto l = [p, &S]() mutable { p = &S; return p; }; auto r = [&] { q = p; }; r(); } fg_Look(q); } }; o(); } // C
void read_rec_d() { CObj T; { CObj *q = nullptr; { CObj S; CObj *p = &T; auto l = [p, &S](auto &self, int n) mutable -> void { p = &S; if (n) self(self, n - 1); }; l(l, 2); auto r = [&] { q = p; }; r(); } fg_Look(q); } } // C
void read_rec_r() { fg_InPl([&] { CObj T; { CObj *q = nullptr; { CObj S; CObj *p = &T; auto l = [p, &S](auto &self, int n) mutable -> void { p = &S; if (n) self(self, n - 1); }; l(l, 2); auto r = [&] { q = p; }; r(); } fg_Look(q); } }); } // C
void read_rec_k() { auto o = [&] { CObj T; { CObj *q = nullptr; { CObj S; CObj *p = &T; auto l = [p, &S](auto &self, int n) mutable -> void { p = &S; if (n) self(self, n - 1); }; l(l, 2); auto r = [&] { q = p; }; r(); } fg_Look(q); } }; o(); } // C
void give_runner_d() { CObj T; { CObj *q = nullptr; { CObj S; CObj *p = &T; auto l = [p, &S]() mutable { p = &S; return p; }; fg_Cl(l); auto r = [&] { return p; }; q = r(); } fg_Look(q); } } // C
void leak_runner_d() { CObj T; { CObj S; CObj *p = &T; auto l = [p, &S]() mutable { p = &S; return p; }; fg_Cl(l); auto r = [&] { return p; }; g_q = r(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: 'T' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void leak_never_r() { fg_InPl([&] { CObj T; { CObj S; CObj *p = &T; auto l = [p, &S]() mutable { p = &S; return p; }; auto r = [&] { return p; }; g_q = r(); } }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: 'T' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void leak_rec_k() { auto o = [&] { CObj T; { CObj S; CObj *p = &T; auto l = [p, &S](auto &self, int n) mutable -> void { p = &S; if (n) self(self, n - 1); }; l(l, 2); auto r = [&] { return p; }; g_q = r(); } }; o(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:202: warning: 'T' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void readbad_runner_d() { CObj *q = nullptr; { CObj T; CObj S; CObj *p = &T; auto l = [p, &S]() mutable { p = &S; return p; }; fg_Cl(l); auto r = [&] { return p; }; q = r(); } g_q = q; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:170: warning: 'T' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'T'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:183: warning: 'T' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void readbad_never_k() { auto o = [&] { CObj *q = nullptr; { CObj T; CObj S; CObj *p = &T; auto l = [p, &S]() mutable { p = &S; return p; }; auto r = [&] { return p; }; q = r(); } g_q = q; }; o(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:174: warning: 'T' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'T'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:187: warning: 'T' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void glob_runner_d() { CObj S; CObj *p = &g_O; auto l = [p, &S]() mutable { p = &S; return p; }; fg_Cl(l); auto r = [&] { return p; }; g_q = r(); } // C
void glob_ref_d() { CObj S; CObj *p = &g_O; auto l = [&] { p = &S; return p; }; fg_Cl(l); auto r = [&] { return p; }; g_q = r(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void badcopy_runner_d() { CObj S; CObj *p = &g_O; auto l = [p, &S]() mutable { p = &S; return p; }; fg_Cl(l); g_q = p; auto z = [p, &S]() mutable { p = &S; return p; }; fg_Cl(z); g_p = z(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:186: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void badcopy_never_k() { auto o = [&] { CObj S; CObj *p = &g_O; auto l = [p, &S]() mutable { p = &S; return p; }; g_q = p; auto z = [p, &S]() mutable { p = &S; return p; }; fg_Cl(z); g_p = z(); }; o(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:190: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
