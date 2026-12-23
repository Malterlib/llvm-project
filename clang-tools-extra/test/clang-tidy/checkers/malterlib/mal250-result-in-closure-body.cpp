// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// An object that a static, a member or a free function gives, in a closure's own body, ends with its run, whatever made it. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using namespace NMib::NContainer; struct CL { int m_n; ~CL(); }; inline int g_n; extern bool g_b; using FF = TCFunction<void ()>;
struct CTh; template <typename T> struct TCUq { TCUq(); TCUq(DMibKeepsArgument TCUq &&); ~TCUq(); T *operator -> () const; T *m_p; TCUq &operator = (DMibKeepsArgument TCUq &&); }; struct CTh { ~CTh(); int f_Stop(); static TCUq<CTh> fs_Start(DMibReturnsPart() FF _f, char const *_pName); template <typename F> static TCUq<CTh> fs_StartT(DMibReturnsPart() F &&_f, char const *_pName, int _n = 0) { return TCUq<CTh>(); } static TCUq<CTh> fs_StartR(DMibReturnsPart() FF const &_f); }; inline TCUq<CTh> g_pT;
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:404: warning: 'fs_StartT' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may n{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:404: warning: 'fs_StartT' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may n{{.*}}
struct CLa { ~CLa(); void f_Wait(); FF m_f; }; struct CPa { FF m_f; int m_n; }; struct CX { CLa f_Create(DMibReturnsPart() CPa const &_P, int _n); template <typename F> CLa f_CreateT(DMibReturnsPart() F &&_f) { return CLa(); } CLa f_Create2(DMibReturnsPart() FF _f) const; }; inline CX g_X; inline CLa g_La;
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:219: warning: 'f_CreateT' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may n{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:219: warning: 'f_CreateT' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may n{{.*}}
struct CSt { FF m_f; template <typename F> static CSt fs_CreateT(DMibReturnsPart() F &&_f) { return CSt(); } static CSt fs_Create(DMibReturnsPart() FF _f); void f_Run() const; }; inline CSt g_St;
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:101: warning: 'fs_CreateT' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:101: warning: 'fs_CreateT' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may {{.*}}
#define N(...) auto n = [&] { __VA_ARGS__ }; n();
void a01() { CL L; auto f = [&] { g_n = L.m_n; }; N(auto pT = CTh::fs_Start([&] { f(); }, "A"); pT->f_Stop();) } // C a static function, a later local
void a02() { CL L; N(auto pT = CTh::fs_Start([&] { g_n = L.m_n; }, "A"); pT->f_Stop();) } // C
void a03() { CL L; N(CTh::fs_Start([&] { g_n = L.m_n; }, "A")->f_Stop();) } // C a temporary
void a04() { CL L; N(auto pT = CTh::fs_StartR([&] { g_n = L.m_n; }); pT->f_Stop();) } // C by reference
void a05() { CL L; N(CPa P; P.m_f = [&] { g_n = L.m_n; }; auto La = g_X.f_Create(P, 1); La.f_Wait();) } // C|W known (right: C|C) a member function
// CHECK-MESSAGES-ON: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { CL L; N(auto La = g_X.f_Create2([&] { g_n = L.m_n; }); La.f_Wait();) } // C a const one
void a07() { CL L; N(g_X.f_Create2([&] { g_n = L.m_n; }).f_Wait();) } // C a temporary
void a08() { CL L; N(auto S = CSt::fs_Create([&] { g_n = L.m_n; }); S.f_Run();) } // C
void a09() { CL L; N(auto S = CSt::fs_Create([&] { g_n = L.m_n; }); auto T = S; T.f_Run();) } // C into a later local
void a10() { CL L; N(TCVector<FF> V; V.f_Insert([&] { g_n = L.m_n; }); V[0]();) } // C|W known (right: C|C) a container
// CHECK-MESSAGES-ON: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a11() { CL L; N(TCVector<CSt> V; V.f_Insert(CSt::fs_Create([&] { g_n = L.m_n; })); V[0].f_Run();) } // C a container of results
void a12() { CL L; auto pT = CTh::fs_Start([&] { g_n = L.m_n; }, "A"); pT->f_Stop(); } // C no closure around
void a13() { CL L; auto La = g_X.f_Create2([&] { g_n = L.m_n; }); La.f_Wait(); } // C
void w01() { CL L; N(g_pT = CTh::fs_Start([&] { g_n = L.m_n; }, "A");) } // C|C known (right: C|W) into a global
void w02() { TCUq<CTh> pT; { CL L; N(pT = CTh::fs_Start([&] { g_n = L.m_n; }, "A");) } pT->f_Stop(); } // C|W into a longer local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but what refers to it is kept here in 'pT', which is declared in a scope enclosing 'L{{.*}}
void w03() { CL L; N(g_La = g_X.f_Create2([&] { g_n = L.m_n; });) } // C|C known (right: C|W)
void w04() { CL L; N(g_St = CSt::fs_Create([&] { g_n = L.m_n; });) } // C|C known (right: C|W)
void w05() { CL L; N(auto S = CSt::fs_Create([&] { g_n = L.m_n; }); g_St = S;) } // C|C known (right: C|W) by a local
void w06() { CL L; N(static auto S = CSt::fs_Create([&] { g_n = L.m_n; }); S.f_Run();) } // C|C known (right: C|W) static
void w07() { TCVector<FF> V; { CL L; N(V.f_Insert([&] { g_n = L.m_n; });) } V[0](); } // C|W a longer container
// CHECK-MESSAGES-ON: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c01() { CL L; auto f = [&] { g_n = L.m_n; }; N(auto pT = CTh::fs_StartT([&] { f(); }, "A"); pT->f_Stop();) } // C the real one: a static function, by a forwarding reference
void c02() { CL L; N(CTh::fs_StartT([&] { g_n = L.m_n; }, "A")->f_Stop();) } // C a temporary (known false: what is called on the result declares nothing, R252, R262)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void c03() { CL L; N(auto La = g_X.f_CreateT([&] { g_n = L.m_n; }); La.f_Wait();) } // C a member function
void c04() { CL L; N(auto S = CSt::fs_CreateT([&] { g_n = L.m_n; }); auto T = S; T.f_Run();) } // C into a later local
void c05() { CL L; N({ auto La = g_X.f_CreateT([&] { g_n = L.m_n; }); La.f_Wait(); }) } // C in a block
void c06() { CL L; auto pT = CTh::fs_StartT([&] { g_n = L.m_n; }, "A"); pT->f_Stop(); } // C no closure around
void c07() { CL L; CPa P; P.m_f = [&] { g_n = L.m_n; }; auto La = g_X.f_Create(P, 1); La.f_Wait(); } // C|W known (right: C|C) direct twin of a05
// CHECK-MESSAGES-ON: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c08() { CL L; TCVector<FF> V; V.f_Insert([&] { g_n = L.m_n; }); V[0](); } // C|W known (right: C|C) direct twin of a10
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c09() { CL L; N(CPa P; P.m_f = [&] { g_n = L.m_n; }; P.m_f();) } // C|C a local alone
void c10() { CL L; N(TCUq<CTh> pT; pT = CTh::fs_StartT([&] { g_n = L.m_n; }, "A"); pT->f_Stop();) } // C assigned to a local
void x01() { CL L; N(g_pT = CTh::fs_StartT([&] { g_n = L.m_n; }, "A");) } // C|W into a global
// CHECK-MESSAGES-ON: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void x02() { TCUq<CTh> pT; { CL L; N(pT = CTh::fs_StartT([&] { g_n = L.m_n; }, "A");) } pT->f_Stop(); } // C|W into a longer local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what refers to it is kept here in 'pT', which is declared in a scope enclosing 'L{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:59: warning: 'L' ends with its scope, but what refers to it is kept here in 'pT', which is declared in a scope enclosing 'L{{.*}}
void x03() { CL L; N(g_La = g_X.f_CreateT([&] { g_n = L.m_n; });) } // C|W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void x04() { CL L; N(auto S = CSt::fs_CreateT([&] { g_n = L.m_n; }); g_St = S;) } // C|W by a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void x05() { CL L; N(static auto S = CSt::fs_CreateT([&] { g_n = L.m_n; }); S.f_Run();) } // C|W static
// CHECK-MESSAGES-ON: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void x06() { CL L; N(new auto(CSt::fs_CreateT([&] { g_n = L.m_n; }));) } // C|W on the heap
// CHECK-MESSAGES-ON: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void y01() { CL L; g_pT = CTh::fs_StartT([&] { g_n = L.m_n; }, "A"); } // C|W direct twin of x01
// CHECK-MESSAGES-ON: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void y02() { TCUq<CTh> pT; { CL L; pT = CTh::fs_StartT([&] { g_n = L.m_n; }, "A"); } pT->f_Stop(); } // C|W direct twin of x02
// CHECK-MESSAGES-ON: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what refers to it is kept here in 'pT', which is declared in a scope enclosing 'L{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:57: warning: 'L' ends with its scope, but what refers to it is kept here in 'pT', which is declared in a scope enclosing 'L{{.*}}
void y03() { CL L; g_La = g_X.f_CreateT([&] { g_n = L.m_n; }); } // C|W direct twin of x03
// CHECK-MESSAGES-ON: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void y04() { CL L; N(auto pT = CTh::fs_StartT([&] { g_n = L.m_n; }, "A"); g_pT = static_cast<TCUq<CTh> &&>(pT);) } // C|W by a local, moved
// CHECK-MESSAGES-ON: :[[@LINE-1]]:82: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void y05() { CL L; auto pT = CTh::fs_StartT([&] { g_n = L.m_n; }, "A"); g_pT = static_cast<TCUq<CTh> &&>(pT); } // C|W its direct twin
// CHECK-MESSAGES-ON: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
