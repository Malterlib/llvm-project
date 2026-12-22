// What makes a guard of a closure can run it before it returns, unless it is declared to keep it (DMibKeepsGivenFunction) or
// is a scope exit: seen or not, a constructor, what only keeps it, which has to declare it.
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not='{{warning|error}}:'
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using namespace NMib; using namespace NMib::NConcurrency; thread_local int t_V; extern int *g_p; extern int g_V;
struct CG1 { ~CG1(); }; CG1 fg_M1(TCFunction<void ()> _f);
struct CG2 { ~CG2(); }; CG2 fg_M2(TCFunction<void ()> const &_f);
struct CG3 { template <typename F> CG3(F &&_f) { _f(); } ~CG3(); };
template <typename F> int fg_Now(F &&_f) { _f(); return 1; } struct CG4 { int m_n; template <typename F> CG4(F &&_f) : m_n(fg_Now(_f)) { } ~CG4(); };
struct CG5 { CG5(TCFunction<void ()> const &_f); ~CG5(); };
struct CG6 { TCFunction<void ()> m_f; template <typename F> CG6(F &&_f) : m_f(_f) { } ~CG6() { m_f(); } };
struct CG7 { TCFunction<void ()> m_f; template <typename F> CG7(F &&_f) { m_f = _f; } ~CG7() { m_f(); } };
template <typename F> struct CG8 { F m_f; CG8(F const &_f) : m_f(_f) { } ~CG8() { m_f(); } }; template <typename F> CG8<F> fg_M8(F const &_f) { return CG8<F>(_f); }
template <typename F> struct CG9 { F m_f; CG9(F &&_f) : m_f(fg_Move(_f)) { } ~CG9() { m_f(); } }; template <typename F> CG9<F> fg_M9(F _f) { return CG9<F>(fg_Move(_f)); }
struct CG10 { TCFunction<void ()> m_f; ~CG10() { m_f(); } }; template <typename F> CG10 fg_M10(F &&_f) { CG10 T; T.m_f = _f; _f(); return T; }
struct CG11 { ~CG11(); }; template <typename F> void fg_In(F &&_f) { _f(); } template <typename F> CG11 fg_M11(F &&_f) { fg_In(_f); return {}; }
struct CG12 { ~CG12(); }; void fg_Un(TCFunction<void ()> const &_f); template <typename F> CG12 fg_M12(F &&_f) { fg_Un(_f); return {}; }
struct CG13 { ~CG13(); }; template <typename F> CG13 fg_M13(F &&_f) { return {}; }
struct CG15 { ~CG15(); }; struct CMk { template <typename F> CG15 f_Make(F &&_f) { _f(); return {}; } }; extern CMk g_Mk;
struct CG16 { ~CG16(); }; template <typename F> CG16 fg_M16(int _n, F &&_f) { _f(); return {}; }
struct CG17 { TCFunction<void ()> m_f; ~CG17() { m_f(); } }; template <typename F> CG17 fg_M17(F _f) { return CG17{[_f] { _f(); }}; }
template <typename F> struct CG18 { F m_f; CG18(F const &_f) : m_f(_f) { } ~CG18() { m_f(); } }; template <typename F> CG18<F> fg_L18(F const &_f) { return CG18<F>(_f); } template <typename F> CG18<F> fg_M18(F const &_f) { return fg_L18(_f); }
void m1() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_M1(Z); g_p = p; } // wrong: unseen, direct
// CHECK: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:84: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m2() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = fg_M1(Z); g_p = p; } // wrong: unseen, direct, may be replaced
// CHECK: :[[@LINE-1]]:38: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:81: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m3() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = fg_M1(Z); } g_p = p; } // wrong: unseen, direct, after its end
// CHECK: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:88: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m4() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M1(Z); g_p = p; } // wrong: unseen, two ways
// CHECK: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:162: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m5() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M1(Z); g_p = p; } // wrong: unseen, two ways, may be replaced
// CHECK: :[[@LINE-1]]:38: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:159: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m6() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = fg_M1(Z); } g_p = p; } // wrong: unseen, two ways, after its end
// CHECK: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:166: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m7() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_M2(Z); g_p = p; } // wrong: unseen wrapper, direct
// CHECK: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:84: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m8() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = fg_M2(Z); g_p = p; } // wrong: unseen wrapper, direct, may be replaced
// CHECK: :[[@LINE-1]]:38: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:81: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m9() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = fg_M2(Z); } g_p = p; } // wrong: unseen wrapper, direct, after its end
// CHECK: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:88: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m10() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M2(Z); g_p = p; } // wrong: unseen wrapper, two ways
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:163: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m11() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M2(Z); g_p = p; } // wrong: unseen wrapper, two ways, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m12() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = fg_M2(Z); } g_p = p; } // wrong: unseen wrapper, two ways, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:167: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m13() { int *p = nullptr; auto Z = [&] { p = &t_V; }; CG3 G(Z); g_p = p; } // wrong: constructor body, direct
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:76: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m14() { int *p = &t_V; auto Z = [&] { p = &g_V; }; CG3 G(Z); g_p = p; } // wrong: constructor body, direct, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:73: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m15() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { CG3 G(Z); } g_p = p; } // wrong: constructor body, direct, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:80: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m16() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; CG3 G(Z); g_p = p; } // wrong: constructor body, two ways
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m17() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; CG3 G(Z); g_p = p; } // wrong: constructor body, two ways, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:151: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m18() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { CG3 G(Z); } g_p = p; } // wrong: constructor body, two ways, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:158: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m19() { int *p = nullptr; auto Z = [&] { p = &t_V; }; CG4 G(Z); g_p = p; } // wrong: constructor initializer, direct
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:76: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m20() { int *p = &t_V; auto Z = [&] { p = &g_V; }; CG4 G(Z); g_p = p; } // wrong: constructor initializer, direct, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:73: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m21() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { CG4 G(Z); } g_p = p; } // wrong: constructor initializer, direct, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:80: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m22() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; CG4 G(Z); g_p = p; } // wrong: constructor initializer, two ways
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m23() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; CG4 G(Z); g_p = p; } // wrong: constructor initializer, two ways, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:151: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m24() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { CG4 G(Z); } g_p = p; } // wrong: constructor initializer, two ways, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:158: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m25() { int *p = nullptr; auto Z = [&] { p = &t_V; }; CG5 G(Z); g_p = p; } // wrong: constructor unseen, direct
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:76: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m26() { int *p = &t_V; auto Z = [&] { p = &g_V; }; CG5 G(Z); g_p = p; } // wrong: constructor unseen, direct, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:73: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m27() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { CG5 G(Z); } g_p = p; } // wrong: constructor unseen, direct, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:80: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m28() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; CG5 G(Z); g_p = p; } // wrong: constructor unseen, two ways
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m29() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; CG5 G(Z); g_p = p; } // wrong: constructor unseen, two ways, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:151: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m30() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { CG5 G(Z); } g_p = p; } // wrong: constructor unseen, two ways, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:158: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m31() { int *p = nullptr; auto Z = [&] { p = &t_V; }; CG6 G(Z); g_p = p; } // right: constructor keeps, direct
// (A known false report.)
// CHECK: :[[@LINE-2]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:76: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m32() { int *p = &t_V; auto Z = [&] { p = &g_V; }; CG6 G(Z); g_p = p; } // wrong: constructor keeps, direct, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:73: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m33() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { CG6 G(Z); } g_p = p; } // wrong: constructor keeps, direct, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:80: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m34() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; CG6 G(Z); g_p = p; } // right: constructor keeps, two ways
// (A known false report.)
// CHECK: :[[@LINE-2]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m35() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; CG6 G(Z); g_p = p; } // wrong: constructor keeps, two ways, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:151: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m36() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { CG6 G(Z); } g_p = p; } // wrong: constructor keeps, two ways, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:158: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m37() { int *p = nullptr; auto Z = [&] { p = &t_V; }; CG7 G(Z); g_p = p; } // right: constructor assigns, direct
// (A known false report.)
// CHECK: :[[@LINE-2]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:76: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m38() { int *p = &t_V; auto Z = [&] { p = &g_V; }; CG7 G(Z); g_p = p; } // wrong: constructor assigns, direct, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:73: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m39() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { CG7 G(Z); } g_p = p; } // wrong: constructor assigns, direct, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:80: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m40() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; CG7 G(Z); g_p = p; } // right: constructor assigns, two ways
// (A known false report.)
// CHECK: :[[@LINE-2]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m41() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; CG7 G(Z); g_p = p; } // wrong: constructor assigns, two ways, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:151: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m42() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { CG7 G(Z); } g_p = p; } // wrong: constructor assigns, two ways, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:158: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m43() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_M8(Z); g_p = p; } // right: template keeps, direct
// (A known false report.)
// CHECK: :[[@LINE-2]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:85: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m44() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = fg_M8(Z); g_p = p; } // wrong: template keeps, direct, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:82: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m45() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = fg_M8(Z); } g_p = p; } // wrong: template keeps, direct, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m46() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M8(Z); g_p = p; } // right: template keeps, two ways
// (A known false report.)
// CHECK: :[[@LINE-2]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:163: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m47() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M8(Z); g_p = p; } // wrong: template keeps, two ways, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m48() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = fg_M8(Z); } g_p = p; } // wrong: template keeps, two ways, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:167: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m49() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_M9(Z); g_p = p; } // right: template forwards, direct
// (A known false report.)
// CHECK: :[[@LINE-2]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:85: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m50() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = fg_M9(Z); g_p = p; } // wrong: template forwards, direct, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:82: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m51() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = fg_M9(Z); } g_p = p; } // wrong: template forwards, direct, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m52() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M9(Z); g_p = p; } // right: template forwards, two ways
// (A known false report.)
// CHECK: :[[@LINE-2]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:163: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m53() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M9(Z); g_p = p; } // wrong: template forwards, two ways, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m54() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = fg_M9(Z); } g_p = p; } // wrong: template forwards, two ways, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:167: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m55() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_M10(Z); g_p = p; } // wrong: runs and keeps, direct
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:86: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m56() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = fg_M10(Z); g_p = p; } // wrong: runs and keeps, direct, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:83: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m57() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = fg_M10(Z); } g_p = p; } // wrong: runs and keeps, direct, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:90: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m58() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M10(Z); g_p = p; } // wrong: runs and keeps, two ways
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:164: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m59() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M10(Z); g_p = p; } // wrong: runs and keeps, two ways, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:161: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m60() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = fg_M10(Z); } g_p = p; } // wrong: runs and keeps, two ways, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m61() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_M11(Z); g_p = p; } // wrong: gives on to what runs, direct
// CHECK: :[[@LINE-1]]:86: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m62() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = fg_M11(Z); g_p = p; } // wrong: gives on to what runs, direct, may be replaced
// CHECK: :[[@LINE-1]]:83: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m63() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = fg_M11(Z); } g_p = p; } // wrong: gives on to what runs, direct, after its end
// CHECK: :[[@LINE-1]]:90: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m64() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M11(Z); g_p = p; } // wrong: gives on to what runs, two ways
// CHECK: :[[@LINE-1]]:164: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m65() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M11(Z); g_p = p; } // wrong: gives on to what runs, two ways, may be replaced
// CHECK: :[[@LINE-1]]:161: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m66() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = fg_M11(Z); } g_p = p; } // wrong: gives on to what runs, two ways, after its end
// CHECK: :[[@LINE-1]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m67() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_M12(Z); g_p = p; } // wrong: gives on to unseen, direct
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:86: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m68() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = fg_M12(Z); g_p = p; } // wrong: gives on to unseen, direct, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:83: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m69() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = fg_M12(Z); } g_p = p; } // wrong: gives on to unseen, direct, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:90: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m70() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M12(Z); g_p = p; } // wrong: gives on to unseen, two ways
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:164: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m71() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M12(Z); g_p = p; } // wrong: gives on to unseen, two ways, may be replaced
// CHECK: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:161: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m72() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = fg_M12(Z); } g_p = p; } // wrong: gives on to unseen, two ways, after its end
// CHECK: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m73() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_M13(Z); g_p = p; } // right: ignores, direct
// (A known false report.)
// CHECK: :[[@LINE-2]]:86: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m74() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = fg_M13(Z); g_p = p; } // wrong: ignores, direct, may be replaced
// CHECK: :[[@LINE-1]]:83: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m75() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = fg_M13(Z); } g_p = p; } // ? ignores, direct, after its end
// CHECK: :[[@LINE-1]]:90: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m76() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M13(Z); g_p = p; } // right: ignores, two ways
// (A known false report.)
// CHECK: :[[@LINE-2]]:164: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m77() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M13(Z); g_p = p; } // wrong: ignores, two ways, may be replaced
// CHECK: :[[@LINE-1]]:161: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m78() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = fg_M13(Z); } g_p = p; } // ? ignores, two ways, after its end
// CHECK: :[[@LINE-1]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m79() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = g_OnScopeExit / Z; g_p = p; } // right: operator, direct
void m80() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = g_OnScopeExit / Z; g_p = p; } // wrong: operator, direct, may be replaced
// CHECK: :[[@LINE-1]]:91: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m81() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = g_OnScopeExit / Z; } g_p = p; } // wrong: operator, direct, after its end
// CHECK: :[[@LINE-1]]:98: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m82() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = g_OnScopeExit / Z; g_p = p; } // right: operator, two ways
void m83() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = g_OnScopeExit / Z; g_p = p; } // wrong: operator, two ways, may be replaced
// CHECK: :[[@LINE-1]]:169: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m84() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = g_OnScopeExit / Z; } g_p = p; } // wrong: operator, two ways, after its end
// CHECK: :[[@LINE-1]]:176: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m91() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = g_Mk.f_Make(Z); g_p = p; } // wrong: a member function, direct
// CHECK: :[[@LINE-1]]:91: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m92() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = g_Mk.f_Make(Z); g_p = p; } // wrong: a member function, direct, may be replaced
// CHECK: :[[@LINE-1]]:88: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m93() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = g_Mk.f_Make(Z); } g_p = p; } // wrong: a member function, direct, after its end
// CHECK: :[[@LINE-1]]:95: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m94() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = g_Mk.f_Make(Z); g_p = p; } // wrong: a member function, two ways
// CHECK: :[[@LINE-1]]:169: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m95() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = g_Mk.f_Make(Z); g_p = p; } // wrong: a member function, two ways, may be replaced
// CHECK: :[[@LINE-1]]:166: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m96() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = g_Mk.f_Make(Z); } g_p = p; } // wrong: a member function, two ways, after its end
// CHECK: :[[@LINE-1]]:173: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m97() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_M16(1, Z); g_p = p; } // wrong: second argument, direct
// CHECK: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m98() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = fg_M16(1, Z); g_p = p; } // wrong: second argument, direct, may be replaced
// CHECK: :[[@LINE-1]]:86: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m99() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = fg_M16(1, Z); } g_p = p; } // wrong: second argument, direct, after its end
// CHECK: :[[@LINE-1]]:93: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m100() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M16(1, Z); g_p = p; } // wrong: second argument, two ways
// CHECK: :[[@LINE-1]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m101() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M16(1, Z); g_p = p; } // wrong: second argument, two ways, may be replaced
// CHECK: :[[@LINE-1]]:165: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m102() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = fg_M16(1, Z); } g_p = p; } // wrong: second argument, two ways, after its end
// CHECK: :[[@LINE-1]]:172: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m103() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_M17(Z); g_p = p; } // right: capture kept, direct
// (A known false report.)
// CHECK: :[[@LINE-2]]:43: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:87: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m104() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = fg_M17(Z); g_p = p; } // wrong: capture kept, direct, may be replaced
// CHECK: :[[@LINE-1]]:40: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:84: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m105() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = fg_M17(Z); } g_p = p; } // wrong: capture kept, direct, after its end
// CHECK: :[[@LINE-1]]:43: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:91: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m106() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M17(Z); g_p = p; } // right: capture kept, two ways
// (A known false report.)
// CHECK: :[[@LINE-2]]:43: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:165: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m107() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M17(Z); g_p = p; } // wrong: capture kept, two ways, may be replaced
// CHECK: :[[@LINE-1]]:40: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:162: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m108() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = fg_M17(Z); } g_p = p; } // wrong: capture kept, two ways, after its end
// CHECK: :[[@LINE-1]]:43: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:169: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m109() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_M18(Z); g_p = p; } // right: two layers, direct
// (A known false report.)
// CHECK: :[[@LINE-2]]:43: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:87: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m110() { int *p = &t_V; auto Z = [&] { p = &g_V; }; auto G = fg_M18(Z); g_p = p; } // wrong: two layers, direct, may be replaced
// CHECK: :[[@LINE-1]]:40: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:84: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m111() { int *p = nullptr; auto Z = [&] { p = &t_V; }; { auto G = fg_M18(Z); } g_p = p; } // wrong: two layers, direct, after its end
// CHECK: :[[@LINE-1]]:43: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:91: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m112() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M18(Z); g_p = p; } // right: two layers, two ways
// (A known false report.)
// CHECK: :[[@LINE-2]]:43: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:165: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m113() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_M18(Z); g_p = p; } // wrong: two layers, two ways, may be replaced
// CHECK: :[[@LINE-1]]:40: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:162: warning: a pointer to thread-local data is stored in the variable 'g_p'
void m114() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; { auto G = fg_M18(Z); } g_p = p; } // wrong: two layers, two ways, after its end
// CHECK: :[[@LINE-1]]:43: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:169: warning: a pointer to thread-local data is stored in the variable 'g_p'
struct DMibKeepsGivenFunction CG20 { CG20(TCFunction<void ()> const &_f); ~CG20(); }; struct CG21 { ~CG21(); }; CG21 fg_M21(DMibKeepsGivenFunction TCFunction<void ()> const &_f); DMibKeepsGivenFunction CG21 fg_M22(TCFunction<void ()> const &_f);
void k1() { int *p = nullptr; auto X = [&] { p = &t_V; }; CG20 G(X); g_p = p; } // right: declared to keep it, the class
// (A known false report.)
// CHECK: :[[@LINE-2]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:76: warning: a pointer to thread-local data is stored in the variable 'g_p'
void k2() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = fg_M21(X); g_p = p; } // right: declared to keep it, the parameter
// (A known false report.)
// CHECK: :[[@LINE-2]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:85: warning: a pointer to thread-local data is stored in the variable 'g_p'
void k3() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = fg_M22(X); g_p = p; } // right: declared to keep it, the function
// (A known false report.)
// CHECK: :[[@LINE-2]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:85: warning: a pointer to thread-local data is stored in the variable 'g_p'
void k4() { int *p = nullptr; auto X = [&] { p = &t_V; }; { auto G = fg_M21(X); } g_p = p; } // wrong: declared to keep it, after its end
// CHECK: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
