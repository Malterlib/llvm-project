// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -fobjc-exceptions -I %S/Inputs
// RUN: clang-tidy %s -checks='-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -std=c++23 -x objective-c++ -fobjc-abi-version=2 -fobjc-arc -fblocks -fobjc-exceptions -I %S/Inputs 2>&1 | FileCheck --allow-empty --check-prefix=OFF %s
// OFF-NOT: {{warning|error}}:

// A named closure is lowered where it is called in an Objective-C method and in a block too, and what a local holds, and when, is told there
// as in a function: one body as a function, a method, a block that is in no function, one that is called where it is written and one that is
// given to a parameter that runs it. W: reported; C: clean.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
typedef void (^FB)(); extern bool g_b; extern int g_n; extern int const *g_p; void fg_Use(int const *_p); void fg_May(); int *fg_Un(); void fg_RunB(DMibRunsGivenFunctionInPlace FB _f);
namespace NForms {
struct CObj { int m_n = 1; }; extern CObj g_O; extern CObj const *g_pO;
struct CText { CText(); CText(CText const &); ~CText(); DMibReturnsPart() char const *f_Get() const; CText &operator = (char const *_p); };
template <typename T> struct TCUniquePointer { TCUniquePointer(); TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); TCUniquePointer &operator = (TCUniquePointer &&); DMibReturnsPart() T *f_Get() const; [[clang::annotate("malterlib-releases-owned")]] T *f_Detach(); private: [[clang::annotate("malterlib-owned-part")]] T *mp_p; };
extern TCUniquePointer<CObj> g_Unique; TCUniquePointer<CObj> fg_Make(); template <typename T> T &&fg_Move(T &_v) { return static_cast<T &&>(_v); }
struct CElem { CElem *m_pParent; }; struct CMap { CMap(); CMap(CMap const &); ~CMap(); CMap &operator = (CMap const &); DMibReturnsPart() CElem &operator [] (int); }; extern CMap g_Map;
} // namespace NForms
using namespace NForms;
// A pointer that is set anew before the closure reads it
void f01() { CObj L; CObj const *p = &L; p = &g_O; auto l = [&] { g_pO = p; }; l(); } // C
__attribute__((objc_root_class)) @interface K01 - (void)m; @end
@implementation K01 - (void)m { CObj L; CObj const *p = &L; p = &g_O; auto l = [&] { g_pO = p; }; l(); } @end // C
FB g_k01 = ^{ CObj L; CObj const *p = &L; p = &g_O; auto l = [&] { g_pO = p; }; l(); }; // C
void s01() { ^{ CObj L; CObj const *p = &L; p = &g_O; auto l = [&] { g_pO = p; }; l(); }(); } // C
void r01() { fg_RunB(^{ CObj L; CObj const *p = &L; p = &g_O; auto l = [&] { g_pO = p; }; l(); }); } // C
// One that is not
void f02() { CObj L; CObj const *p = &g_O; p = &L; auto l = [&] { g_pO = p; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
__attribute__((objc_root_class)) @interface K02 - (void)m; @end
@implementation K02 - (void)m { CObj L; CObj const *p = &g_O; p = &L; auto l = [&] { g_pO = p; }; l(); } @end // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
FB g_k02 = ^{ CObj L; CObj const *p = &g_O; p = &L; auto l = [&] { g_pO = p; }; l(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void s02() { ^{ CObj L; CObj const *p = &g_O; p = &L; auto l = [&] { g_pO = p; }; l(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r02() { fg_RunB(^{ CObj L; CObj const *p = &g_O; p = &L; auto l = [&] { g_pO = p; }; l(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// Given something global
void f03() { auto l = [](CObj const *_p) { g_pO = _p; }; l(&g_O); } // C
__attribute__((objc_root_class)) @interface K03 - (void)m; @end
@implementation K03 - (void)m { auto l = [](CObj const *_p) { g_pO = _p; }; l(&g_O); } @end // C
FB g_k03 = ^{ auto l = [](CObj const *_p) { g_pO = _p; }; l(&g_O); }; // C
void s03() { ^{ auto l = [](CObj const *_p) { g_pO = _p; }; l(&g_O); }(); } // C
void r03() { fg_RunB(^{ auto l = [](CObj const *_p) { g_pO = _p; }; l(&g_O); }); } // C
// Gives back a part of the other argument
void f04() { auto f = [&](CText const &_n, CText &o_v) -> char const * { return o_v.f_Get(); }; CText V; char const *p = nullptr; { CText N; p = f(N, V); } (void)*p; } // C
__attribute__((objc_root_class)) @interface K04 - (void)m; @end
@implementation K04 - (void)m { auto f = [&](CText const &_n, CText &o_v) -> char const * { return o_v.f_Get(); }; CText V; char const *p = nullptr; { CText N; p = f(N, V); } (void)*p; } @end // C
FB g_k04 = ^{ auto f = [&](CText const &_n, CText &o_v) -> char const * { return o_v.f_Get(); }; CText V; char const *p = nullptr; { CText N; p = f(N, V); } (void)*p; }; // C
void s04() { ^{ auto f = [&](CText const &_n, CText &o_v) -> char const * { return o_v.f_Get(); }; CText V; char const *p = nullptr; { CText N; p = f(N, V); } (void)*p; }(); } // C
void r04() { fg_RunB(^{ auto f = [&](CText const &_n, CText &o_v) -> char const * { return o_v.f_Get(); }; CText V; char const *p = nullptr; { CText N; p = f(N, V); } (void)*p; }); } // C
// Gives back the other argument
void f05() { int *p = nullptr; auto f = [&](int *_p, int *_q) -> int * { return _q; }; { int L = 0; p = f(&L, nullptr); } fg_May(); (void)p; } // C
__attribute__((objc_root_class)) @interface K05 - (void)m; @end
@implementation K05 - (void)m { int *p = nullptr; auto f = [&](int *_p, int *_q) -> int * { return _q; }; { int L = 0; p = f(&L, nullptr); } fg_May(); (void)p; } @end // C
FB g_k05 = ^{ int *p = nullptr; auto f = [&](int *_p, int *_q) -> int * { return _q; }; { int L = 0; p = f(&L, nullptr); } fg_May(); (void)p; }; // C
void s05() { ^{ int *p = nullptr; auto f = [&](int *_p, int *_q) -> int * { return _q; }; { int L = 0; p = f(&L, nullptr); } fg_May(); (void)p; }(); } // C
void r05() { fg_RunB(^{ int *p = nullptr; auto f = [&](int *_p, int *_q) -> int * { return _q; }; { int L = 0; p = f(&L, nullptr); } fg_May(); (void)p; }); } // C
// Gives back the argument
void f06() { int *p = nullptr; auto f = [&](int *_p) -> int * { return _p; }; { int L = 0; p = f(&L); } fg_May(); (void)*p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
__attribute__((objc_root_class)) @interface K06 - (void)m; @end
@implementation K06 - (void)m { int *p = nullptr; auto f = [&](int *_p) -> int * { return _p; }; { int L = 0; p = f(&L); } fg_May(); (void)*p; } @end // W
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
FB g_k06 = ^{ int *p = nullptr; auto f = [&](int *_p) -> int * { return _p; }; { int L = 0; p = f(&L); } fg_May(); (void)*p; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
void s06() { ^{ int *p = nullptr; auto f = [&](int *_p) -> int * { return _p; }; { int L = 0; p = f(&L); } fg_May(); (void)*p; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
void r06() { fg_RunB(^{ int *p = nullptr; auto f = [&](int *_p) -> int * { return _p; }; { int L = 0; p = f(&L); } fg_May(); (void)*p; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
// Gives back what it isn't given
void f07() { int *p = nullptr; auto f = [&](int *_p) -> int * { fg_Use(_p); return fg_Un(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } // C
__attribute__((objc_root_class)) @interface K07 - (void)m; @end
@implementation K07 - (void)m { int *p = nullptr; auto f = [&](int *_p) -> int * { fg_Use(_p); return fg_Un(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; } @end // C
FB g_k07 = ^{ int *p = nullptr; auto f = [&](int *_p) -> int * { fg_Use(_p); return fg_Un(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; }; // C
void s07() { ^{ int *p = nullptr; auto f = [&](int *_p) -> int * { fg_Use(_p); return fg_Un(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; }(); } // C
void r07() { fg_RunB(^{ int *p = nullptr; auto f = [&](int *_p) -> int * { fg_Use(_p); return fg_Un(); }; { int L = 0; p = f(&L); } fg_May(); (void)p; }); } // C
// An owner that is released
void f08() { auto p = fg_Make(); g_pO = p.f_Get(); p.f_Detach(); } // C
__attribute__((objc_root_class)) @interface K08 - (void)m; @end
@implementation K08 - (void)m { auto p = fg_Make(); g_pO = p.f_Get(); p.f_Detach(); } @end // C
FB g_k08 = ^{ auto p = fg_Make(); g_pO = p.f_Get(); p.f_Detach(); }; // C
void s08() { ^{ auto p = fg_Make(); g_pO = p.f_Get(); p.f_Detach(); }(); } // C
void r08() { fg_RunB(^{ auto p = fg_Make(); g_pO = p.f_Get(); p.f_Detach(); }); } // C
// An owner that is moved to a global one
void f09() { auto p = fg_Make(); g_pO = p.f_Get(); g_Unique = static_cast<TCUniquePointer<CObj> &&>(p); } // C
__attribute__((objc_root_class)) @interface K09 - (void)m; @end
@implementation K09 - (void)m { auto p = fg_Make(); g_pO = p.f_Get(); g_Unique = static_cast<TCUniquePointer<CObj> &&>(p); } @end // C
FB g_k09 = ^{ auto p = fg_Make(); g_pO = p.f_Get(); g_Unique = static_cast<TCUniquePointer<CObj> &&>(p); }; // C
void s09() { ^{ auto p = fg_Make(); g_pO = p.f_Get(); g_Unique = static_cast<TCUniquePointer<CObj> &&>(p); }(); } // C
void r09() { fg_RunB(^{ auto p = fg_Make(); g_pO = p.f_Get(); g_Unique = static_cast<TCUniquePointer<CObj> &&>(p); }); } // C
// An owner that ends
void f10() { auto p = fg_Make(); g_pO = p.f_Get(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
__attribute__((objc_root_class)) @interface K10 - (void)m; @end
@implementation K10 - (void)m { auto p = fg_Make(); g_pO = p.f_Get(); } @end // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
FB g_k10 = ^{ auto p = fg_Make(); g_pO = p.f_Get(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void s10() { ^{ auto p = fg_Make(); g_pO = p.f_Get(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void r10() { fg_RunB(^{ auto p = fg_Make(); g_pO = p.f_Get(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
// Linked by a closure, one goes on
void f11() { CMap A; CMap B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); g_Map = A; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
__attribute__((objc_root_class)) @interface K11 - (void)m; @end
@implementation K11 - (void)m { CMap A; CMap B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); g_Map = A; } @end // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
FB g_k11 = ^{ CMap A; CMap B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); g_Map = A; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void s11() { ^{ CMap A; CMap B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); g_Map = A; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r11() { fg_RunB(^{ CMap A; CMap B; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); g_Map = A; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// Linked by a closure, both stay
void f12() { CMap B; CMap A; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); } // C
__attribute__((objc_root_class)) @interface K12 - (void)m; @end
@implementation K12 - (void)m { CMap B; CMap A; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); } @end // C
FB g_k12 = ^{ CMap B; CMap A; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); }; // C
void s12() { ^{ CMap B; CMap A; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); }(); } // C
void r12() { fg_RunB(^{ CMap B; CMap A; auto l = [&] { A[0].m_pParent = &B[0]; }; l(); }); } // C
// The parameter of a closure ends with the call
void f13() { int const *q = nullptr; auto f = [&](int _n) { q = &_n; }; f(1); (void)*q; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing '_n''s and can be read after '_n' ends; ke{{.*}}
__attribute__((objc_root_class)) @interface K13 - (void)m; @end
@implementation K13 - (void)m { int const *q = nullptr; auto f = [&](int _n) { q = &_n; }; f(1); (void)*q; } @end // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing '_n''s and can be read after '_n' ends; ke{{.*}}
FB g_k13 = ^{ int const *q = nullptr; auto f = [&](int _n) { q = &_n; }; f(1); (void)*q; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing '_n''s and can be read after '_n' ends; ke{{.*}}
void s13() { ^{ int const *q = nullptr; auto f = [&](int _n) { q = &_n; }; f(1); (void)*q; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing '_n''s and can be read after '_n' ends; ke{{.*}}
void r13() { fg_RunB(^{ int const *q = nullptr; auto f = [&](int _n) { q = &_n; }; f(1); (void)*q; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: '_n' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing '_n''s and can be read after '_n' ends; ke{{.*}}
// A local of a closure
void f14() { int const *q = nullptr; auto f = [&] { int m = 1; q = &m; }; f(); (void)*q; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'm''s and can be read after 'm' ends; keep {{.*}}
__attribute__((objc_root_class)) @interface K14 - (void)m; @end
@implementation K14 - (void)m { int const *q = nullptr; auto f = [&] { int m = 1; q = &m; }; f(); (void)*q; } @end // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'm' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'm''s and can be read after 'm' ends; keep {{.*}}
FB g_k14 = ^{ int const *q = nullptr; auto f = [&] { int m = 1; q = &m; }; f(); (void)*q; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'm' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'm''s and can be read after 'm' ends; keep {{.*}}
void s14() { ^{ int const *q = nullptr; auto f = [&] { int m = 1; q = &m; }; f(); (void)*q; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'm' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'm''s and can be read after 'm' ends; keep {{.*}}
void r14() { fg_RunB(^{ int const *q = nullptr; auto f = [&] { int m = 1; q = &m; }; f(); (void)*q; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'm' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'm''s and can be read after 'm' ends; keep {{.*}}
// The variable around the closure, kept in it
void f15() { int L = 1; auto l = [&] { g_p = &L; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
__attribute__((objc_root_class)) @interface K15 - (void)m; @end
@implementation K15 - (void)m { int L = 1; auto l = [&] { g_p = &L; }; l(); } @end // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
FB g_k15 = ^{ int L = 1; auto l = [&] { g_p = &L; }; l(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void s15() { ^{ int L = 1; auto l = [&] { g_p = &L; }; l(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r15() { fg_RunB(^{ int L = 1; auto l = [&] { g_p = &L; }; l(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// Only used in it
void f16() { int L = 1; auto l = [&] { fg_Use(&L); }; l(); l(); } // C
__attribute__((objc_root_class)) @interface K16 - (void)m; @end
@implementation K16 - (void)m { int L = 1; auto l = [&] { fg_Use(&L); }; l(); l(); } @end // C
FB g_k16 = ^{ int L = 1; auto l = [&] { fg_Use(&L); }; l(); l(); }; // C
void s16() { ^{ int L = 1; auto l = [&] { fg_Use(&L); }; l(); l(); }(); } // C
void r16() { fg_RunB(^{ int L = 1; auto l = [&] { fg_Use(&L); }; l(); l(); }); } // C
// Through a closure in a closure
void f17() { int L = 1; auto k = [&](int const *_p) { g_p = _p; }; auto l = [&] { k(&L); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
__attribute__((objc_root_class)) @interface K17 - (void)m; @end
@implementation K17 - (void)m { int L = 1; auto k = [&](int const *_p) { g_p = _p; }; auto l = [&] { k(&L); }; l(); } @end // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
FB g_k17 = ^{ int L = 1; auto k = [&](int const *_p) { g_p = _p; }; auto l = [&] { k(&L); }; l(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void s17() { ^{ int L = 1; auto k = [&](int const *_p) { g_p = _p; }; auto l = [&] { k(&L); }; l(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r17() { fg_RunB(^{ int L = 1; auto k = [&](int const *_p) { g_p = _p; }; auto l = [&] { k(&L); }; l(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
