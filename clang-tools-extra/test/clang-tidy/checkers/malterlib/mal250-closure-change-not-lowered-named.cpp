// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// The same by the name of the pointer, and in every way of the other closure (R268).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
struct CObj { int f_Get() const; int m_n; }; extern bool g_b; inline CObj *g_p; inline CObj *g_q; void fg_May(); extern int g_n; using FF = NMib::NFunction::TCFunction<void ()>; inline FF g_f; template <typename F> void fg_Un(F const &_f) { }
using CMap = NMib::NContainer::TCMap<int, int>; void fg_KeepO(DMibKeepsArgument CObj const &_o); struct CV { CObj *m_p = nullptr; }; inline CV g_V;
void name_x() { { CObj S; CObj *p = nullptr; auto k = [&] { p = &S; };  auto l = [&] { k(); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void name_n() { { CObj S; CObj *p = nullptr; auto k = [&] { p = &S; }; auto m = [&] { k(); }; auto l = [&] { k(); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:134: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void name_f() { { CObj S; CObj *p = nullptr; auto k = [&] { p = &S; }; FF m = [&] { k(); }; m(); auto l = [&] { k(); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void name_r() { { CObj S; CObj *p = nullptr; auto k = [&] { p = &S; }; auto m = [&](auto &self, int n) -> void { k(); if (n) self(self, n - 1); }; m(m, 2); auto l = [&] { k(); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:196: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void namecopy_x() { { CObj S; CObj *p = nullptr; auto k = [&] { p = &S; };  k(); auto l = [p] { return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void namecopy_n() { { CObj S; CObj *p = nullptr; auto k = [&] { p = &S; }; auto m = [&] { k(); }; k(); auto l = [p] { return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:138: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void namecopy_f() { { CObj S; CObj *p = nullptr; auto k = [&] { p = &S; }; FF m = [&] { k(); }; m(); k(); auto l = [p] { return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void namecopy_r() { { CObj S; CObj *p = nullptr; auto k = [&] { p = &S; }; auto m = [&](auto &self, int n) -> void { k(); if (n) self(self, n - 1); }; m(m, 2); k(); auto l = [p] { return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:200: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void keep_x() { { CObj S; CObj *p = nullptr; auto k = [&] { p = &S; };  auto l = [&] { k(); g_q = p; }; l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void keep_n() { { CObj S; CObj *p = nullptr; auto k = [&] { p = &S; }; auto m = [&] { k(); }; auto l = [&] { k(); g_q = p; }; l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void keep_f() { { CObj S; CObj *p = nullptr; auto k = [&] { p = &S; }; FF m = [&] { k(); }; m(); auto l = [&] { k(); g_q = p; }; l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void keep_r() { { CObj S; CObj *p = nullptr; auto k = [&] { p = &S; }; auto m = [&](auto &self, int n) -> void { k(); if (n) self(self, n - 1); }; m(m, 2); auto l = [&] { k(); g_q = p; }; l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:183: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void lentkeep_x() { { CObj S; CObj *p = nullptr; auto k0 = [](CObj *&_r, CObj *_s) { _r = _s; }; auto k = [&] { CObj *z; k0(z, nullptr); };  auto l = [&] { k0(p, &S); g_q = p; }; l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:174: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void lentkeep_n() { { CObj S; CObj *p = nullptr; auto k0 = [](CObj *&_r, CObj *_s) { _r = _s; }; auto k = [&] { CObj *z; k0(z, nullptr); }; auto m = [&] { k(); }; auto l = [&] { k0(p, &S); g_q = p; }; l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:196: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void lentkeep_f() { { CObj S; CObj *p = nullptr; auto k0 = [](CObj *&_r, CObj *_s) { _r = _s; }; auto k = [&] { CObj *z; k0(z, nullptr); }; FF m = [&] { k(); }; m(); auto l = [&] { k0(p, &S); g_q = p; }; l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:199: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void lentkeep_r() { { CObj S; CObj *p = nullptr; auto k0 = [](CObj *&_r, CObj *_s) { _r = _s; }; auto k = [&] { CObj *z; k0(z, nullptr); }; auto m = [&](auto &self, int n) -> void { k(); if (n) self(self, n - 1); }; m(m, 2); auto l = [&] { k0(p, &S); g_q = p; }; l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:258: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void lentref_x() { { CObj S; CObj *p = nullptr; auto k0 = [](CObj *&_r, CObj *_s) { _r = _s; }; auto k = [&] { CObj *z; k0(z, nullptr); };  auto l = [&]() -> CObj & { k0(p, &S); return *p; }; g_q = &l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:199: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void lentref_n() { { CObj S; CObj *p = nullptr; auto k0 = [](CObj *&_r, CObj *_s) { _r = _s; }; auto k = [&] { CObj *z; k0(z, nullptr); }; auto m = [&] { k(); }; auto l = [&]() -> CObj & { k0(p, &S); return *p; }; g_q = &l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:221: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void lentref_f() { { CObj S; CObj *p = nullptr; auto k0 = [](CObj *&_r, CObj *_s) { _r = _s; }; auto k = [&] { CObj *z; k0(z, nullptr); }; FF m = [&] { k(); }; m(); auto l = [&]() -> CObj & { k0(p, &S); return *p; }; g_q = &l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:224: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void lentref_r() { { CObj S; CObj *p = nullptr; auto k0 = [](CObj *&_r, CObj *_s) { _r = _s; }; auto k = [&] { CObj *z; k0(z, nullptr); }; auto m = [&](auto &self, int n) -> void { k(); if (n) self(self, n - 1); }; m(m, 2); auto l = [&]() -> CObj & { k0(p, &S); return *p; }; g_q = &l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:283: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void lentlocal_x() { { CObj S; CObj *q; CObj *p = nullptr; auto k0 = [](CObj *&_r, CObj *_s) { _r = _s; }; auto k = [&] { CObj *z; k0(z, nullptr); };  { CObj T; auto l = [&] { k0(p, &T); return p; }; q = l(); } q->f_Get(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'T' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'T'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:205: warning: 'T' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'T'{{.*}}
void lentlocal_n() { { CObj S; CObj *q; CObj *p = nullptr; auto k0 = [](CObj *&_r, CObj *_s) { _r = _s; }; auto k = [&] { CObj *z; k0(z, nullptr); }; auto m = [&] { k(); }; { CObj T; auto l = [&] { k0(p, &T); return p; }; q = l(); } q->f_Get(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'T' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'T'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:227: warning: 'T' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'T'{{.*}}
void lentlocal_f() { { CObj S; CObj *q; CObj *p = nullptr; auto k0 = [](CObj *&_r, CObj *_s) { _r = _s; }; auto k = [&] { CObj *z; k0(z, nullptr); }; FF m = [&] { k(); }; m(); { CObj T; auto l = [&] { k0(p, &T); return p; }; q = l(); } q->f_Get(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'T' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'T'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:230: warning: 'T' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'T'{{.*}}
void lentlocal_r() { { CObj S; CObj *q; CObj *p = nullptr; auto k0 = [](CObj *&_r, CObj *_s) { _r = _s; }; auto k = [&] { CObj *z; k0(z, nullptr); }; auto m = [&](auto &self, int n) -> void { k(); if (n) self(self, n - 1); }; m(m, 2); { CObj T; auto l = [&] { k0(p, &T); return p; }; q = l(); } q->f_Get(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'T' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'T'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:289: warning: 'T' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'T'{{.*}}
