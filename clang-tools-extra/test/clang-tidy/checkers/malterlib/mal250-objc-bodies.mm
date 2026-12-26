// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -fobjc-exceptions -I %S/Inputs
// RUN: clang-tidy %s -checks='-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -std=c++23 -x objective-c++ -fobjc-abi-version=2 -fobjc-arc -fblocks -fobjc-exceptions -I %S/Inputs 2>&1 | FileCheck --allow-empty --check-prefix=OFF %s
// OFF-NOT: {{warning|error}}:

// What an Objective-C method and a block keep or return of their own is judged as of a function and a closure (7.2, 7.3, 7.5),
// and a closure written in one is in place by the same rules (3.2). W: reported; C: clean.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#define KEEPS DMibKeepsArgument
#define PART DMibReturnsPart()
#define RUNS DMibRunsGivenFunctionInPlace
typedef void (^FB)();
extern "C" int printf(const char *, ...);
int const *g_p; int g_n; void (^g_f)(); struct CAny { void *m_p[4]; template <typename F> CAny(F const &_f) : m_p{new F(_f)} { } template <typename F> CAny &operator = (F const &_f) { m_p[0] = new F(_f); return *this; } void operator () () const; }; extern CAny g_x;
void fg_Use(int const *_p); void fg_ExtB(void (^_f)()); void fg_ExtL(CAny _f);
void fg_RunB(RUNS void (^_f)()); template <typename F> void fg_RunL(RUNS F &&_f) { _f(); }
__attribute__((objc_root_class)) @interface CO { @public int const *m_p; } + (id)alloc; - (id)copy;
- (void)keepDeclared:(int const &) KEEPS _r; - (void)keepSeen:(int const &) KEEPS _r;
- (void)lookDeclared:(int const &)_r; - (void)lookSeen:(int const &)_r;
- (void)changeDeclared:(int &)_r;
- (int const *)partDeclared:(int const &) PART _r; - (int const *)partSeen:(int const &) PART _r;
- (int const *)noneDeclared:(int const &)_r;
+ (void)classKeep:(int const &) KEEPS _r;
- (void)run:(void (^)()) RUNS _f; - (void)ext:(void (^)())_f;
@end
struct CX { int const *m_p; void f_KeepDeclared(int const &_r KEEPS); void f_LookDeclared(int const &_r); void f_LookSeen(int const &_r) { fg_Use(&_r); } void f_ChangeDeclared(int &_r); };
void fg_KeepDeclared(KEEPS int const &_r); void fg_KeepSeen(KEEPS int const &_r) { g_p = &_r; } int const *fg_PartDeclared(PART int const &_r); int const *fg_PartSeen(PART int const &_r) { return &_r; } int const *fg_NoneDeclared(int const &_r);
@implementation CO
+ (id)alloc { return nullptr; }
- (id)copy { return self; }
- (void)keepDeclared:(int const &)_r { }
- (void)keepSeen:(int const &)_r { g_p = &_r; } // C declared so
- (void)lookDeclared:(int const &)_r { }
- (void)lookSeen:(int const &)_r { fg_Use(&_r); } // C
- (void)changeDeclared:(int &)_r { }
- (int const *)partDeclared:(int const &)_r { return nullptr; }
- (int const *)partSeen:(int const &)_r { return &_r; } // C declared so
- (int const *)noneDeclared:(int const &)_r { return nullptr; }
+ (void)classKeep:(int const &)_r { }
- (void)run:(void (^)())_f { _f(); }
- (void)ext:(void (^)())_f { }
- (void)a03 { int L = 1; g_p = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
- (int const *)a04 { int L = 1; return &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
- (int const *)a05:(int const &)_r { return &_r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
- (void)a06:(int const *)_p { g_p = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be rea{{.*}}
- (void)a07:(int const &)_r { m_p = &_r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
- (void)a08:(int)_v { g_p = &_v; } // W a parameter by value
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: '_v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where {{.*}}
- (int const *)a09 { static int s_L = 1; return &s_L; } // C
- (int const *)a10 { int L = 1; int const *q = &L; q = nullptr; return q; } // C
- (int)a11 { int L = 1; return L; } // C
- (int const *)a12 { int L = 1; int const *q = &L; if (g_n) return q; return nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
- (int const *)a13 { int L = 1; auto f = [&] { return &L; }; return f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
- (void)a14 { int L = 1; auto f = [&] { fg_Use(&L); }; f(); } // C
- (void)a15 { int L = 1; int const *q = &L; auto f = [q] { fg_Use(q); }; f(); f(); } // C
- (void)a16 { int L = 1; int const *q = &L; g_x = [q] { fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
- (void)a17:(int const *)_p { int const *q = _p; if (*q) fg_Use(q); } // C
- (int const &)a18 { int L = 1; return L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
- (void)a19 { int L = 1; [&] { g_p = &L; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
- (void)a20 { int L = 1; fg_RunL([&] { fg_Use(&L); }); } // C
- (void)a21 { int L = 1; auto f = [&] { fg_Use(&L); }; fg_RunL(f); } // C
- (void)a22 { int L = 1; { int const *q; { int M = 1; q = &M; } fg_Use(q); } } // W a holder that outlives it
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'M' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'M''s and can be read after 'M' ends; keep {{.*}}
- (void)j01:(CO *)_o { int L = 1; @synchronized (self) { g_p = &L; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
- (void)j02 { int L = 1; @try { g_p = &L; } @catch (CO *e) { } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
- (void)j03 { int L = 1; for (CO *Each in (id)nullptr) { g_p = &L; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
- (void)j04 { int const *q = nullptr; { int L = 1; auto f = [&] { q = &L; }; f(); } } // W a holder outside
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
- (void)j05 { int L = 1; auto f = [&](int _n) { return &L; }; int const *p = f(1); fg_Use(p); } // C
- (void)j06 { int L = 1; FB f = ^{ fg_Use(&L); }; f(); g_f = ^{ }; } // C
- (void)j07 { int L = 1; int const *q = &L; FB f = ^{ fg_Use(q); }; f(); } // C
- (void)j08 { int L = 1; int const *q = &L; FB f = ^{ fg_Use(q); }; f(); g_f = f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
- (void)j09 { int L = 1; auto f = [&] { auto g = [&] { fg_Use(&L); }; g(); }; f(); } // C
- (void)j10 { int L = 1; auto f = [&] { g_p = &L; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
- (void)j11 { int L = 1; ^{ auto f = [&] { fg_Use(&L); }; f(); }(); } // C
- (void)j12 { int const *p = nullptr; { int L = 1; auto f = [&] { p = &L; }; f(); p = nullptr; } fg_Use(p); } // C, but reported: what a closure stores into a variable outside has no order
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
- (int const *)j13 { int L = 1; auto f = [&]() -> int const * { return nullptr; }; return f(); } // C
- (void)j14:(int const &)_r { auto f = [&] { g_p = &_r; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
@end
// The same in functions.
void fg_x01(int const &_r) { fg_Use(&_r); } // C
int const *fg_x03() { int L = 1; g_p = &L; return nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
int const *fg_x04() { int L = 1; return &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
int const *fg_x05(int const &_r) { return &_r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
void fg_x06(int const *_p) { g_p = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be rea{{.*}}
struct CX7 { int const *m_p; void a07(int const &_r) { m_p = &_r; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void fg_x08(int _v) { g_p = &_v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: '_v' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where {{.*}}
int const *fg_x09() { static int s_L = 1; return &s_L; } // C
int const *fg_x10() { int L = 1; int const *q = &L; q = nullptr; return q; } // C
int fg_x11() { int L = 1; return L; } // C
int const *fg_x12() { int L = 1; int const *q = &L; if (g_n) return q; return nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
int const *fg_x13() { int L = 1; auto f = [&] { return &L; }; return f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void fg_x14() { int L = 1; auto f = [&] { fg_Use(&L); }; f(); } // C
void fg_x15() { int L = 1; int const *q = &L; auto f = [q] { fg_Use(q); }; f(); f(); } // C
void fg_x16() { int L = 1; int const *q = &L; g_x = [q] { fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void fg_x17(int const *_p) { int const *q = _p; if (*q) fg_Use(q); } // C
int const &fg_x18() { int L = 1; return L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void fg_x19() { int L = 1; [&] { g_p = &L; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void fg_x20() { int L = 1; fg_RunL([&] { fg_Use(&L); }); } // C
void fg_x21() { int L = 1; auto f = [&] { fg_Use(&L); }; fg_RunL(f); } // C
void fg_x22() { int L = 1; { int const *q; { int M = 1; q = &M; } fg_Use(q); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'M' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'M''s and can be read after 'M' ends; keep {{.*}}
void k04() { int const *q = nullptr; { int L = 1; auto f = [&] { q = &L; }; f(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
void k05() { int L = 1; auto f = [&](int _n) { return &L; }; int const *p = f(1); fg_Use(p); } // C
void k12() { int const *p = nullptr; { int L = 1; auto f = [&] { p = &L; }; f(); p = nullptr; } fg_Use(p); } // C, but reported: what a closure stores into a variable outside has no order
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
void k14(int const &_r) { auto f = [&] { g_p = &_r; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
// A block's body, and a closure's.
void b01() { g_f = ^{ int L = 1; g_p = &L; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b02() { ^{ int L = 1; g_p = &L; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b03() { int const *(^f)() = ^int const *{ int L = 1; return &L; }; fg_Use(f()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void b04() { auto f = ^{ int L = 1; return &L; }; fg_Use(f()); } // W the type isn't written
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void b05() { auto f = ^(int const &_r) { g_p = &_r; }; f(g_n); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void b06() { auto f = ^(int const &_r) { fg_Use(&_r); }; f(g_n); } // C
void b07() { auto f = ^(int const &_r) { return &_r; }; fg_Use(f(g_n)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
void b08() { auto f = ^(int const &_r KEEPS) { g_p = &_r; }; f(g_n); } // C declared so
void b09() { g_f = ^{ int L = 1; auto f = [&] { fg_Use(&L); }; f(); }; } // C
void b10() { g_f = ^{ int L = 1; int const *q = &L; fg_Use(q); }; } // C
int (^g_b11)() = ^{ int L = 1; g_p = &L; return L; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void (^g_b12)() = ^{ int L = 1; auto f = [&] { fg_Use(&L); }; f(); }; // C
void c01() { g_x = [] { int L = 1; g_p = &L; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c02() { [] { int L = 1; g_p = &L; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c03() { auto f = []() -> int const *{ int L = 1; return &L; }; fg_Use(f()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void c04() { auto f = [] { int L = 1; return &L; }; fg_Use(f()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void c05() { g_x = [](int const &_r) { g_p = &_r; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void c06() { auto f = [](int const &_r) { fg_Use(&_r); }; f(g_n); } // C
void c07() { g_x = [](int const &_r) { return &_r; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
void c08() { g_x = [](int const &_r KEEPS) { g_p = &_r; }; } // C
void c09() { g_x = [] { int L = 1; auto f = [&] { fg_Use(&L); }; f(); }; } // C
void c10() { g_x = [] { int L = 1; int const *q = &L; fg_Use(q); }; } // C
auto g_c11 = [] { int L = 1; g_p = &L; return L; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
auto g_c12 = [] { int L = 1; auto f = [&] { fg_Use(&L); }; f(); }; // C
