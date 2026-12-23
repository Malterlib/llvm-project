// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// What is kept by an object in a closure's own body ends with its run, before the variables of the bodies around. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
struct CL { int m_n; ~CL(); }; inline int g_n; extern bool g_b; void fg_RunIP(DMibRunsGivenFunctionInPlace auto &&_f) { _f(); } 
template <typename F> struct TCEx { F m_f; TCEx(DMibKeepsArgument F _f) : m_f(_f) {} ~TCEx(); void f_Run() const; TCEx const &f_Self() const; }; template <typename F> TCEx<F> fg_Ex(DMibReturnsPart() F _f) { return TCEx<F>(_f); }
struct CAny { CAny(); CAny(DMibKeepsArgument auto &&_f) { m_p = new auto(_f); } void *m_p = nullptr; CAny(CAny const &); CAny &operator = (DMibKeepsArgument CAny const &); ~CAny(); void f_Run() const; }; inline CAny g_Any; CAny fg_Any(DMibKeepsArgument auto &&_f) { return CAny(_f); }
void a01() { CL L; (void)fg_Ex([&] { return L.m_n; }); } // C|C direct
void a02() { CL L; auto n = [&] { (void)fg_Ex([&] { return L.m_n; }); }; n(); } // C|C nested
void a03() { CL L; auto n = [&] { fg_Ex([&] { return L.m_n; }); }; n(); } // C|C discarded
void a04() { CL L; auto n = [&] { fg_Ex([&] { return L.m_n; }).f_Run(); }; n(); } // C|W used (known false: what is called on the result declares nothing, R252, R262)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a05() { CL L; auto n = [&] { auto m = [&] { (void)fg_Ex([&] { return L.m_n; }); }; m(); }; n(); } // C|C two deep
void a06() { CL L; [&] { (void)fg_Ex([&] { return L.m_n; }); }(); } // C|C direct call
void a07() { CL L; fg_RunIP([&] { (void)fg_Ex([&] { return L.m_n; }); }); } // C|C in place
void a08() { CL L; auto n = [&] { auto E = fg_Ex([&] { return L.m_n; }); E.f_Run(); }; n(); } // C|C a local
void a09() { CL L; auto n = [&](int _x) { (void)fg_Ex([&] { return L.m_n + _x; }); }; n(1); } // C|C with a parameter
void a10() { CL L; auto f = [&](int _x) { return L.m_n + _x; }; auto n = [&](int _x) { (void)fg_Ex([&] { return f(_x); }); }; n(1); } // C|C through another closure
void a11() { CL L; auto n = [&] { if (g_b) (void)fg_Ex([&] { return L.m_n; }); }; n(); } // C|C in an if
void a12() { CL L; auto n = [&] { fg_Any([&] { g_n = L.m_n; }).f_Run(); }; n(); } // C|W an erased one (as in the function itself: a free function or a function object that keeps)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a13() { CL L; auto n = [&] { CAny([&] { g_n = L.m_n; }).f_Run(); }; n(); } // C|W a temporary object (as in the function itself: a free function or a function object that keeps)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a14() { CL L; auto n = [&] { CAny E([&] { g_n = L.m_n; }); E.f_Run(); }; n(); } // C|C a local object
void a15() { CL L; auto n = [&] { auto &r = L; (void)fg_Ex([&] { return r.m_n; }); }; n(); } // C|C a name of it
void w01() { CL L; auto n = [&] { g_Any = fg_Any([&] { g_n = L.m_n; }); }; n(); } // C|W kept in a global
// CHECK-MESSAGES-ON: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w02() { CL L; auto n = [&] { return fg_Ex([&] { return L.m_n; }); }; auto E = n(); g_Any = [E] { E.f_Run(); }; } // C|W given back and kept
// CHECK-MESSAGES-ON: :[[@LINE-1]]:98: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
auto w03() { CL L; auto n = [&] { return fg_Ex([&] { return L.m_n; }); }; return n(); } // C|W given back twice
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w04() { CL L; auto n = [&] { new auto(fg_Ex([&] { return L.m_n; })); }; n(); } // C|W on the heap
// CHECK-MESSAGES-ON: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void w05() { CL L; g_Any = [&] { (void)fg_Ex([&] { return L.m_n; }); }; } // C|W the outer one leaves
// CHECK-MESSAGES-ON: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:29: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w06() { CL L; auto n = [&] { static auto E = fg_Any([&] { g_n = L.m_n; }); }; n(); } // C|W static
// CHECK-MESSAGES-ON: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w07() { CL L; auto n = [&] { fg_Any([&] { g_n = L.m_n; }).f_Run(); }; g_Any = n; } // C|W the outer one kept
// CHECK-MESSAGES-ON: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:84: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void w08() { CL L; CAny E; auto n = [&] { CL M; E = fg_Any([&] { g_n = M.m_n; }); }; n(); E.f_Run(); } // C|W a local of the closure
// CHECK-MESSAGES-ON: :[[@LINE-1]]:60: warning: 'M' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:61: warning: 'M' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b01() { CL L; fg_Any([&] { g_n = L.m_n; }).f_Run(); } // C|W direct twin of a12
// CHECK-MESSAGES-ON: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b02() { CL L; CAny([&] { g_n = L.m_n; }).f_Run(); } // C|W direct twin of a13
// CHECK-MESSAGES-ON: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a16() { CL L; auto n = [&] { auto E = fg_Ex([&] { return L.m_n; }); auto F = fg_Ex([E] { E.f_Run(); return 1; }); F.f_Run(); }; n(); } // C|C one in another
void a17() { CL L; auto n = [L] { (void)fg_Ex([&] { return L.m_n; }); }; n(); } // C|C the closure's own copy
void a18() { CL L; auto n = [&] { for (int i = 0; i < 2; ++i) (void)fg_Ex([&] { return L.m_n + i; }); }; n(); } // C|C in a loop
void w09() { CL L; CAny E; auto n = [&] { E = CAny([&] { g_n = L.m_n; }); }; { n(); } g_Any = E; } // C|W into a local around that leaves
// CHECK-MESSAGES-ON: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:95: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void w10() { CL L; auto n = [&] { auto E = fg_Any([&] { g_n = L.m_n; }); g_Any = E; }; n(); } // C|W by a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w11() { CAny E; { CL L; auto n = [&] { E = CAny([&] { g_n = L.m_n; }); }; n(); } E.f_Run(); } // C|W a longer local around
// CHECK-MESSAGES-ON: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but what refers to it is kept here in 'E', which is declared in a scope enclosing 'L'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w12() { CL L; auto n = [&] { auto &r = fg_Ex([&] { return L.m_n; }).f_Self(); static auto *p = &r; (void)p; }; n(); } // C|W its address kept
// CHECK-MESSAGES-ON: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:101: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives w{{.*}}
