// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// RUN: clang-tidy %s -checks='-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --allow-empty --check-prefix=OFF %s
// OFF-NOT: {{warning|error}}:

// The initializer of a variable, a default argument and a default member initializer keep and return as a function's body does (7.5):
// a local of a closure that is called there, a temporary. One of a default argument ends with the call that uses it.
// W: reported; C: clean.

#include "malterlib-actor-phase.h"
#define PART DMibReturnsPart()
#define KEEPS DMibKeepsArgument
struct CText { CText(); CText(char const *_p); ~CText(); PART char const *f_GetStr() const; char *m_p; };
struct CLook { CLook(KEEPS CText const &_s); char const *m_p; };
struct CAgg { int const *m_p; }; int g_n; int const *g_p; int const &fg_Id(PART int const &_r); int const *fg_P(PART int const &_r); int const *fg_None(int const &_r);
void d01(CText const &_s = CText("x")); // C a temporary of the call
void d02(char const *_p = CText("x").f_GetStr()); // C ends with the call
void d03(int const &_r = 5); // C
void d04(int const *_p = fg_P(5)); // C
void d05(CLook _v = CText("x")); // C
void d06(int const *_p = &g_n, int _n = 3, char const *_q = "x"); // C
void d07(CAgg _a = CAgg{[] { int L = 1; int const *q = &L; return q; }()}); // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void d08(int const *_p = [] { return fg_P(5); }()); // W the temporary ends in the closure
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
void d09(int const *_p = [](int const &_r) { return fg_P(_r); }(5)); // C the call's temporary
struct CD10 { CD10(int const *_p = [] { int L = 1; int const *q = &L; return q; }()); void f(int const *_p = &g_n); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
template <typename T> void d11(T const *_p = [] { T L = 1; T const *q = &L; return q; }()); void d11u() { d11<int>(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void d12() { void f(int const *_p = [] { static int s = 1; return &s; }()); f(); } // C
int const &g_01 = 5; // C extended
char const *g_02 = CText("x").f_GetStr(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
CText const &g_03 = CText("x"); // C
CLook g_04 = CText("x"); // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
int const *g_05 = fg_P(5); // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
CAgg g_06{fg_P(5)}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
CAgg g_07{&g_n}; // C
int const *g_08 = &fg_Id(g_n); // C
int g_09 = fg_Id(5); // C a copy
int const *g_10 = fg_None(5); // C its own body answers
int const *g_11[2] = {&g_n, fg_P(5)}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
static CText g_12 = CText("x"); // C
struct CM { static inline char const *ms_p = CText("x").f_GetStr(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
struct CN { char const *m_p = CText("x").f_GetStr(); CText m_s = CText("y"); int m_n = 4; int const *m_q = &m_n; }; // W in each constructor
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
CN g_CN;
struct CA { char const *m_p = CText("x").f_GetStr(); int m_n; }; CA g_CA{.m_n = 1}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
struct CB { CText m_s = CText("y"); int m_k = 4; int const *m_q = &m_k; int m_n; }; CB g_CB{.m_n = 1}; // C a view of its own part
struct CC { int const &m_r = 5; int m_n; }; CC g_CC{.m_n = 1}; // C
struct CE { CLook m_v = CText("x"); int m_n; }; CE g_CE{.m_n = 1}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void f_x() { static char const *s_p = CText("x").f_GetStr(); char const *p = CText("x").f_GetStr(); g_p = fg_P(5); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:107: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
thread_local char const *g_14 = CText("x").f_GetStr(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
constexpr int gc_n = [] { int L = 1; int const *q = &L; return *q; }(); // C
int const *g_16 = [] { int L = 1; int const *q = &L; q = &g_n; return q; }(); // C
int const *g_17 = g_n ? [] { int L = 1; int const *q = &L; return q; }() : nullptr; // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
int const *g_18 = (g_p = [] { int L = 1; int const *q = &L; return q; }(), &g_n); // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
int const *g_19 = [] { int L = 1; auto f = [&] { int const *q = &L; return q; }; return f(); }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:82: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
int const *g_20 = [] { auto f = [] { return &g_n; }; return f(); }(); // C
int const *(*g_21)() = [] { int L = 1; int const *q = &L; return q; }; // W its own body
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
CAgg g_22 = [] { int L = 1; return CAgg{&L}; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
CAgg g_23 = [] { return CAgg{&g_n}; }(); // C
struct CFn { CFn(decltype(nullptr)); template <typename F> CFn(F const &_f) : m_p(nullptr) { } ~CFn(); void *m_p; };
template <typename T> struct TCe { void f(CFn &&_f = nullptr); void g(CFn const &_f = nullptr); void h(T const &_v = T(1)); void i(int const *_p = fg_P(5)); void j(char const *_p = CText("x").f_GetStr()); void k(int const *_p = [] { return fg_P(5); }()); }; // W the last one
// CHECK-MESSAGES: :[[@LINE-1]]:229: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
void fe01() { TCe<int> e; e.f(); e.g(); e.h(); e.i(); e.j(); e.k(); } // C
template <typename F = CFn, typename T> void fg_e03(T const &_v, F &&_f = [](T const &_x) { }) { } void fe03() { fg_e03(1); } // C
template <typename T> void fg_e04(T const &_v = T(), T &&_w = 1, CLook const &_l = CText("x"), CAgg _a = CAgg{fg_P(5)}); void fe04() { fg_e04<int>(); } // C
template <typename T> T const &gv_e05 = T(1); int const &g_e05 = gv_e05<int>; // C extended
template <typename T> struct TCm { T const *m_p = fg_P(5); T const &m_r = 5; int m_n; }; TCm<int> g_m{.m_n = 1}; // W the pointer, not the reference
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
template <typename T> struct TCs { static T const *ms_p; }; template <typename T> T const *TCs<T>::ms_p = [] { T L = 1; T const *q = &L; return q; }(); int const *g_e07 = TCs<int>::ms_p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:138: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
template <typename T> struct TCn { T m_v; TCn(T const &_v = [] { T L = 1; auto f = [&] { return L; }; return f(); }()); }; TCn<int> g_n8; // C
void fe09() { auto f = [](int const &_r = 5, CFn &&_f = nullptr) { }; f(); auto g = [](auto _x, int const &_r = 5) { }; g(1); } // C
void d13(CAgg _a = CAgg{fg_P(5)}); // C the same in no template
void d14(CLook const &_l = CText("x"), CLook &&_m = CText("y")); // C
void d15(int const *_p = (g_p = fg_P(5), &g_n)); // W kept beyond the call
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void d16(CAgg _a = [] { return CAgg{fg_P(5)}; }()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void d17(CText const &_a = CText("x"), CAgg const &_b = CAgg{fg_P(5)}); // C
void fg_Use(int const *_p);
int g_1 = [] { int L = 1; g_p = &L; return L; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
int g_2 = [] { int L = 1; int const *q = &L; g_p = q; return L; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
int g_3 = [] { int L = g_n; g_p = &L; return L; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
int const *g_4 = [] { int L = 1; g_p = &L; return nullptr; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
bool g_6 = [] { int L = 1; g_p = &L; return true; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void f7() { static int s = [] { int L = 1; g_p = &L; return L; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
int g_8 = [](int const &_r) { g_p = &_r; return 1; }(5); // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
int g_9 = [] { int L = 1; auto f = [&] { g_p = &L; }; f(); return L; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// Beside the same in functions.
int const *g_p01 = [] { int L = 1; int const *q = &L; return q; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
int g_p02 = [] { int L = 1; return L; }(); // C
int g_p03 = [] { int L = 1; auto f = [&] { fg_Use(&L); return L; }; return f(); }(); // C
int g_p04 = [] { int L = 1; g_p = &L; return L; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
int const *g_p05 = [] { static int s_L = 1; return &s_L; }(); // C
struct CPI { static int const *ms_p; int const *m_p = [] { int L = 1; int const *q = &L; return q; }(); int m_n = [] { int L = 1; return L; }(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:90: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
int const *CPI::ms_p = [] { int L = 1; int const *q = &L; return q; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void i08(int const *_p = [] { int L = 1; int const *q = &L; return q; }()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void i09(int _n = [] { int L = 1; return L; }(), int const *_p = &g_n); // C
struct CPA { int const *m_p = [] { int L = 1; int const *q = &L; return q; }(); int m_n; }; CPA g_PA{.m_n = 1}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
thread_local int const *g_p11 = [] { int L = 1; int const *q = &L; return q; }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void i13() { static int const *s_p = [] { int L = 1; int const *q = &L; return q; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:73: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
int const *g_p14 = [](int const *_p) { return _p; }(&g_n); // C
int const *g_p15 = [](int _v) { int const *q = &_v; return q; }(1); // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: '_v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: '_v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it o{{.*}}
template <typename T> T const *gv_i16 = [] { T L = 1; T const *q = &L; return q; }(); int const *g_p16 = gv_i16<int>; // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
int const *y01() { int const *p = [] { int L = 1; int const *q = &L; return q; }(); return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:92: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
int y02() { int n = [] { int L = 1; return L; }(); return n; } // C
int y03() { int n = [] { int L = 1; auto f = [&] { fg_Use(&L); return L; }; return f(); }(); return n; } // C
int y04() { int n = [] { int L = 1; g_p = &L; return L; }(); return n; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
int const *y05() { int const *p = [] { static int s_L = 1; return &s_L; }(); return p; } // C
void y06() { g_p = [] { int L = 1; int const *q = &L; return q; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
int const *y12() { return [] { int L = 1; int const *q = &L; return q; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
int const *y14() { return [](int const *_p) { return _p; }(&g_n); } // C
int const *y15() { return [](int _v) { int const *q = &_v; return q; }(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it o{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: '_v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it o{{.*}}
