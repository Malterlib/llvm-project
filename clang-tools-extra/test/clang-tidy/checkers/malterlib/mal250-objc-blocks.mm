// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -fobjc-exceptions -I %S/Inputs
// RUN: clang-tidy %s -checks='-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -std=c++23 -x objective-c++ -fobjc-abi-version=2 -fobjc-arc -fblocks -fobjc-exceptions -I %S/Inputs 2>&1 | FileCheck --allow-empty --check-prefix=OFF %s
// OFF-NOT: {{warning|error}}:

// What a block captures is judged as what a closure does (3.4.5, 7.2.7): a view that it has a copy of leaves with it, unless it is
// called where it is written, given to a parameter that is declared to run it in place, or held by locals of which nothing else is
// done. A `__block` variable is the block's own: only what it holds leaves. W: reported; C: clean.

#include "mal250-objc/system-blocks.h"
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#define RUNS DMibRunsGivenFunctionInPlace
int const *fg_P(DMibReturnsPart() int const &_r); struct CL { void *m_p; template <typename F> CL(F const &_f) : m_p(new F(_f)) { } }; CL *g_l; typedef void (^FB)(); FB g_f; int const *g_p; int g_n; bool g_b; void fg_Use(int const *_p); void fg_ExtB(FB _f); void fg_RunB(RUNS FB _f); struct CS { FB m_f; int const *m_q; }; CS g_s; FB fg_Make(FB _f);
extern "C" int printf(const char *, ...); void fg_OursNoEscape(__attribute__((noescape)) FB _f);
#define KEEPS DMibKeepsArgument
#define PART DMibReturnsPart()
struct CAny { void *m_p[4]; template <typename F> CAny(F const &_f) : m_p{new F(_f)} { } template <typename F> CAny &operator = (F const &_f) { m_p[0] = new F(_f); return *this; } void operator () () const; }; extern CAny g_x;
void fg_ExtL(CAny _f); template <typename F> void fg_RunL(RUNS F &&_f) { _f(); }
__attribute__((objc_root_class)) @interface CO - (void)run:(void (^)()) RUNS _f; - (void)ext:(void (^)())_f; @end
void k01() { int L = 1; int const *q = &L; g_f = ^{ fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void k02() { int L = 1; int &r = L; g_f = ^{ fg_Use(&r); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void k03() { __block int L = 1; g_f = ^{ L = 2; }; } // C
void k04() { int L = 1; g_f = ^{ printf("%d", L); }; } // C
void k05() { int L = 1; int const *q = &L; fg_ExtB(^{ fg_Use(q); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void k06() { int L = 1; int const *q = &L; ^{ fg_Use(q); }(); } // C
void k07() { int L = 1; int const *q = &L; fg_RunB(^{ fg_Use(q); }); } // C
void (^k08())() { int L = 1; int const *q = &L; return ^{ fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void k09() { int L = 1; int const *q = &L; void (^f)() = ^{ fg_Use(q); }; f(); } // C
void k10() { int L = 1; int const *q = &L; void (^f)() = ^{ fg_Use(q); }; g_f = f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void k11() { int L = 1; int const *q = &L; void (^f)() = ^{ fg_Use(q); }; fg_RunB(f); if (f) f(); } // C
void k12(int const &_r) { g_f = ^{ fg_Use(&_r); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void k13(int const *_p) { g_f = ^{ fg_Use(_p); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be rea{{.*}}
void k14(int const &_r) { ^{ g_p = &_r; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void k15() { int L = 1; int const *q = &L; ^{ g_p = q; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void k16(int const &_r) { ^{ fg_Use(&_r); }(); } // C
void k17(CO *_o) { int L = 1; int const *q = &L; [_o run:^{ fg_Use(q); }]; } // C
void k18(CO *_o) { int L = 1; int const *q = &L; [_o ext:^{ fg_Use(q); }]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void k19(int const &_r) { fg_RunB(^{ g_p = &_r; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void k20() { int L = 1; int const *q = &L; fg_RunB(^{ g_p = q; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void k21() { void (^f)(); { int L = 1; int const *q = &L; f = ^{ fg_Use(q); }; } f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'L' ends with its scope, but what refers to it is kept here in 'f', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
void k22() { void (^f)(); int L = 1; int const *q = &L; f = ^{ fg_Use(q); }; f(); } // C
void k23() { int L = 1; int const *q = &L; g_x = [q] { ^{ fg_Use(q); }(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void k24() { int L = 1; int const *q = &L; ^{ g_f = ^{ fg_Use(q); }; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void k25() { int L = 1; int const *q = &L; ^{ ^{ fg_Use(q); }(); }(); } // C
void k26() { int L = 1; int const *q = &L; q = &g_n; g_f = ^{ fg_Use(q); }; } // C
void k27() { int L = 1; int const *q = &L; [&] { ^{ fg_Use(q); }(); }(); } // C
void k28() { int L = 1; int const *q = &L; void (^f)() = ^{ fg_Use(q); }; g_f = ^{ f(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
int const *k29() { int L = 1; int const *q = &L; return ^{ return q; }(); } // W what a block called here gives
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void k30() { __block int L = 1; g_p = &L; } // W the variable moves (3.4.5)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void l01() { int L = 1; int const *q = &L; g_x = [q] { fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void l02() { int L = 1; int &r = L; g_x = [&r] { fg_Use(&r); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void l04() { int L = 1; g_x = [L] { printf("%d", L); }; } // C
void l05() { int L = 1; int const *q = &L; fg_ExtL([q] { fg_Use(q); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void l06() { int L = 1; int const *q = &L; [q] { fg_Use(q); }(); } // C
void l07() { int L = 1; int const *q = &L; fg_RunL([q] { fg_Use(q); }); } // C
CAny l08() { int L = 1; int const *q = &L; return [q] { fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void l09() { int L = 1; int const *q = &L; auto f = [q] { fg_Use(q); }; f(); } // C
void l10() { int L = 1; int const *q = &L; auto f = [q] { fg_Use(q); }; g_x = f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void l11() { int L = 1; int const *q = &L; auto f = [q] { fg_Use(q); }; fg_RunL(f); f(); } // C
void l12(int const &_r) { g_x = [&_r] { fg_Use(&_r); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void l13(int const *_p) { g_x = [_p] { fg_Use(_p); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be rea{{.*}}
void l14(int const &_r) { [&_r] { g_p = &_r; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void l15() { int L = 1; int const *q = &L; [q] { g_p = q; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void l16(int const &_r) { [&_r] { fg_Use(&_r); }(); } // C
void l19(int const &_r) { fg_RunL([&_r] { g_p = &_r; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void l20() { int L = 1; int const *q = &L; fg_RunL([q] { g_p = q; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void l24() { int L = 1; int const *q = &L; [q] { g_x = [q] { fg_Use(q); }; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void l25() { int L = 1; int const *q = &L; [q] { [q] { fg_Use(q); }(); }(); } // C
void l26() { int L = 1; int const *q = &L; q = &g_n; g_x = [q] { fg_Use(q); }; } // C
void l28() { int L = 1; int const *q = &L; auto f = [q] { fg_Use(q); }; g_x = [f] { f(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:80: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
int const *l29() { int L = 1; int const *q = &L; return [q] { return q; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void a01() { int L = 1; int const *q = &L; (g_b ? ^{ fg_Use(q); } : ^{ })(); } // C
void a02() { int L = 1; int const *q = &L; FB f = g_b ? ^{ fg_Use(q); } : ^{ }; f(); } // C
void a03() { int L = 1; int const *q = &L; FB f = ^{ fg_Use(q); }; FB g = f; g(); } // C
void a04() { int L = 1; int const *q = &L; FB f = ^{ fg_Use(q); }; FB g = f; g_f = g; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a05() { int L = 1; int const *q = &L; CS s; s.m_f = ^{ fg_Use(q); }; s.m_f(); } // W a member isn't followed: a block leaves (3.4.5)
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a06() { int L = 1; int const *q = &L; g_s.m_f = ^{ fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a07() { int L = 1; int const *q = &L; FB f[2] = {^{ fg_Use(q); }, ^{ }}; f[0](); } // W not followed
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a08() { int L = 1; int const *q = &L; static FB s_f = ^{ fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a09() { int L = 1; int const *q = &L; FB f = ^{ fg_Use(q); }; [&] { f(); }(); } // C
void a10() { int L = 1; int const *q = &L; FB f = ^{ fg_Use(q); }; ^{ f(); }(); } // C
void a11() { int L = 1; int const *q = &L; FB f = ^{ fg_Use(q); }; fg_RunB(^{ f(); }); } // C
void a12() { int L = 1; int const *q = &L; FB f = ^{ fg_Use(q); }; fg_ExtB(^{ f(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a13() { int L = 1; int const *q = &L; (void)^{ fg_Use(q); }; } // C
void a14() { FB h; { int L = 1; int const *q = &L; FB f = ^{ fg_Use(q); }; h = ^{ f(); }; } h(); } // W by the block that captured it
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but what refers to it is kept here in 'h', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
void a15() { int L = 1; int const *q = &L; __block FB f; f = ^{ fg_Use(q); if (g_b) f(); }; f(); } // C a recursion that stays
void a16() { int L = 1; int const *q = &L; __block FB f; f = ^{ fg_Use(q); g_f = f; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a17() { int L = 1; int const *q = &L; fg_ExtB(^{ fg_Use(q); }); q = &g_n; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a18() { int L = 1; int const *q = &L; FB f = ^{ fg_Use(q); }; if (f && g_b) f(); f = nullptr; } // C
void a19() { int L = 1; int const *q = &L; (^{ fg_Use(q); })(); } // C
void a20() { int L = 1; int const *q = &L; id o = ^{ fg_Use(q); }; } // W converted to an object
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a21(int const &_r) { FB f = ^{ fg_Use(&_r); }; f(); } // C
void a22(int const &_r) { FB f = ^{ g_p = &_r; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void a23(int _v) { g_f = ^{ fg_Use(&_v); }; } // C its own copy
void a24() { int L[3] = {1}; int const *q = L; g_f = ^{ fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b01() { __block int L = 1; g_f = ^{ L = 2; }; L = 3; } // C
void b02() { int L = 1; __block int const *q = &L; g_f = ^{ fg_Use(q); }; } // W what it holds
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b03() { int L = 1; __block int const *q = &L; q = &g_n; g_f = ^{ fg_Use(q); }; } // C, but reported: what a `__block` variable was given before has no order
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b04() { int L = 1; __block int const *q = nullptr; g_f = ^{ fg_Use(q); }; q = &L; } // W given it after
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:84: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b05() { int L = 1; __block int const *q = nullptr; ^{ fg_Use(q); }(); q = &L; fg_Use(q); } // C
void b06() { __block CS s; int L = 1; g_f = ^{ fg_Use(s.m_q); }; s.m_q = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b07() { __block int const *q = nullptr; { int L = 1; q = &L; fg_Use(q); q = nullptr; } g_f = ^{ fg_Use(q); }; } // C, but reported: the same
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:99: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b08() { __block int const *q = nullptr; ^{ int L = 1; q = &L; }(); } // W a block's local into the variable outside
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b09() { __block int L = 1; int const *q = &L; g_f = ^{ L = 2; }; fg_Use(q); } // C ? in the frame only
void b10() { for (;;) { int L = 1; __block int const *q = nullptr; q = &L; g_f = ^{ fg_Use(q); }; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:82: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c01(CS *_s) { _s->m_f = ^{ int L = 1; _s->m_q = &L; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
FB c02() { int L = 1; int const *q = &L; return fg_Make(^{ fg_Use(q); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c03() { int L = 1; auto f = [&] { return &L; }; g_f = ^{ fg_Use(f()); }; } // W a closure that a block captured
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c04() { int L = 1; auto f = [&] { return &L; }; ^{ fg_Use(f()); }(); } // C, but reported: a closure that a block captures leaves
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c05() { g_f = ^{ int const *p; { int L = 1; p = &L; } fg_Use(p); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
int const *c06() { return ^(int const &_r) { return &_r; }(g_n); } // W the block's own parameter
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
int const *c07() { int L = 1; return ^(int const *_p) { return _p; }(&L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibReturns{{.*}}
int const *c08() { return ^{ return &g_n; }(); } // C
int const *c09() { int L = 1; int const *q = &L; int const *p = ^{ return q; }(); fg_Use(p); return nullptr; } // C
int const *c10() { int L = 1; return ^{ return &L; }(); } // W the block's own copy
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is returned here; keep it only in what ends no later than the closure
void d01() { ^{ int const *q; q = fg_P(5); fg_Use(q); }(); } // W the temporary ends with its expression
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'q', which can be read after that; keep it only in w{{.*}}
void d02() { g_f = ^{ int const *q; q = fg_P(5); fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'q', which can be read after that; keep it only in w{{.*}}
void d03() { g_f = ^{ fg_Use(fg_P(5)); }; } // C
void e02() { g_l = new CL([] { int const *q; q = fg_P(5); fg_Use(q); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'q', which can be read after that; keep it only in w{{.*}}
void e03() { g_l = new CL([] { fg_Use(fg_P(5)); }); } // C
void f01() { int L = 1; ^{ int const *p = &L; fg_Use(p); }(); } // C
void f02() { int L = 1; ^{ g_p = &L; }(); } // W the block's copy ends with it
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void f03() { int L = 1; fg_RunB(^{ g_p = &L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void f04() { int L = 1; g_f = ^{ g_p = &L; }; } // C, a limit: 13.1.67
void f05() { int L = 1; ^{ int const *p; { int const *q = &L; p = q; } fg_Use(p); }(); } // C
void f12() { int L = 1; [L] { g_p = &L; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can be read after that, or captured by a clos{{.*}}
void f14() { int L = 1; g_l = new CL([L] { g_p = &L; }); } // C
void g01() { int L = 1; auto f = ^{ return &L; }; fg_Use(f()); } // C the copy lives in what f holds
void g02() { int L = 1; auto f = ^{ return &L; }; if (f) { } } // C nothing runs it
void g11() { int L = 1; auto f = [L] { return &L; }; fg_Use(f()); } // C
void x4_a01() { int L = 1; int const *q = &L; sys_Sync(^{ fg_Use(q); }); } // C the system's declaration
void x4_a02() { int L = 1; int const *q = &L; sys_Async(^{ fg_Use(q); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void x4_a03(CSystem *_o) { int L = 1; int const *q = &L; [_o each:^{ fg_Use(q); }]; } // C
void x4_a04(CSystem *_o) { int L = 1; int const *q = &L; [_o later:^{ fg_Use(q); }]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void x4_a05() { int L = 1; int const *q = &L; fg_OursNoEscape(^{ fg_Use(q); }); } // W ours: nobody holds its body to it
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void x4_a06(CSystem *_o) { int L = 1; [_o look:&L]; [_o take:&L]; } // C
void x4_a07() { int L = 1; int const *q = &L; FB f = ^{ fg_Use(q); }; sys_Sync(f); } // C
template <typename T> struct TC { T *m_p; void f(T const &_r) { ^{ fg_Use(&_r); }(); FB f = ^{ fg_Use(&_r); }; f(); } }; void x4_b01u() { TC<int>().f(g_n); } // C
template <typename T> struct TD { T const *m_p; void f(T const &_r) { ^{ m_p = &_r; }(); } }; void x4_b02u() { TD<int>().f(g_n); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
template <typename T> void fg_b03(T _v) { int L = 1; int const *q = &L; g_f = ^{ fg_Use(q); }; } void x4_b03u() { fg_b03(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
struct CM { int const *m_p; int m_n; void f(int const &_r) { ^{ m_p = &_r; }(); } void g() { g_f = ^{ fg_Use(&m_n); }; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
struct CN { int m_n; void g() { g_f = ^{ fg_Use(&m_n); }; } }; // C the object: not asked yet (7.2.1g)
struct CHasBlock { FB m_f; CHasBlock(int const &_r) : m_f(^{ fg_Use(&_r); }) { } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
struct CT { int const *m_p; CT(int const &_r) : m_p(^{ return &_r; }()) { } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
struct CU { int const *m_p; CU(int const &_r) { ^{ m_p = &_r; }(); } ~CU() { int L = 1; ^{ g_p = &L; }(); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:98: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
auto g_b09 = [](int const &_r) { g_f = ^{ fg_Use(&_r); }; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
FB g_b10 = ^{ int L = 1; g_f = ^{ fg_Use(&L); }; }; // C a copy
FB g_b11 = ^{ int L = 1; int const *q = &L; g_f = ^{ fg_Use(q); }; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void x4_b12() { int a[3] = {1, 2, 3}; for (auto &Each : a) { ^{ fg_Use(&Each); }(); } } // C
void x4_b13() { int a[3] = {1, 2, 3}; for (auto &Each : a) { g_f = ^{ fg_Use(&Each); }; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'a' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
struct CP { int a; int b; }; void x4_b14() { CP L{1, 2}; auto &[x, y] = L; int const *q = &x; g_f = ^{ fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void x4_b15() { int L = 1; int const *q = &L; auto l = [q] { return ^{ fg_Use(q); }; }; l()(); } // C a block a closure returns, called at once
void x4_b16() { int L = 1; int const *q = &L; if (FB f = ^{ fg_Use(q); }) f(); } // C
void x4_b17() { int L = 1; int const *q = &L; for (FB f = ^{ fg_Use(q); }; g_n; f()) { } } // C
void x4_b18() { int L = 1; int const *q = &L; FB f = nullptr; if (g_n) f = ^{ fg_Use(q); }; else f = ^{ }; f(); } // C
void x4_b19() { int L = 1; int const *q = &L; FB f = ^{ fg_Use(q); }; FB const &r = f; r(); } // W ? by a reference: not followed
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
int const *x4_b20(int const *_p) { ^{ if (_p) fg_Use(_p); }(); return nullptr; } // C
void x4_b21(int const *_p) { ^{ int const *q = _p; g_p = q; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be rea{{.*}}
void x4_b22(int const *_p) { ^{ int const *q = _p; fg_Use(q); }(); } // C
void x4_b23() { int const *q; ^{ static int s = 1; g_p = &s; }(); } // C
void x4_b24() { int L = 1; int const *q = &L; q = &g_n; ^{ g_p = q; }(); } // C
void x4_b25(int const &_r KEEPS) { ^{ g_p = &_r; }(); g_f = ^{ fg_Use(&_r); }; } // C declared so
void x4_b27(int _n, ...) { ^{ fg_Use(nullptr); }(); } // C
void x4_c24() { int L = 1; int const *q = &L; q = &g_n; [q] { g_p = q; }(); } // C
