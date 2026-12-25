// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -fobjc-exceptions -I %S/Inputs
// RUN: clang-tidy %s -checks='-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -std=c++23 -x objective-c++ -fobjc-abi-version=2 -fobjc-arc -fblocks -fobjc-exceptions -I %S/Inputs 2>&1 | FileCheck --allow-empty --check-prefix=OFF %s
// OFF-NOT: {{warning|error}}:

// What a block has of what it names: a copy of its own of a local, of a closure's copy and of a parameter by value; the same object of a
// reference, of a `__block` variable, and of what a closure around the block captured by reference. (A closure's `[r]` of a reference is a
// copy, a block's isn't.) The value of a statement expression is given on. W: reported; C: clean.

#include "mal250-objc/system-blocks.h"
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#define RUNS DMibRunsGivenFunctionInPlace
typedef void (^FB)(); extern FB g_f; extern int const *g_p; extern bool g_b; void fg_Use(int const *_p); void fg_ExtB(FB _f); void fg_RunB(RUNS FB _f); FB fg_Same(FB _f); struct CS { FB m_f; int const *m_q; }; extern CS g_s; struct CL { void *m_p; template <typename F> CL(F const &_f) : m_p(new F(_f)) { } }; extern CL *g_l; extern "C" void *_Block_copy(const void *);
struct CX { int m_n = 1; ~CX(); }; void fg_X(CX const &_x); struct COw { CX *m_p; COw(COw const &); ~COw(); CX *operator -> () const; }; COw fg_Ow(); int const &fg_PartR(DMibReturnsPart() CX const &_x);
__attribute__((objc_root_class)) @interface CO @property (copy) FB Prop; @end
#define USE fg_Use(q)
void r01() { CX L; g_f = ^{ fg_X(L); }; } // C a copy
void r02() { CX L; g_f = ^{ fg_Use(&L.m_n); }; } // C a copy
void r03() { CX L; g_l = new CL([L] { fg_X(L); }); } // C the twin
void r04() { CX L; CX &r = L; g_f = ^{ fg_X(r); }; } // W a reference: the same object
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r05() { CX L; CX const &r = L; g_f = ^{ fg_X(r); }; } // W const
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r06() { CX L; auto &r = L; g_l = new CL([&r] { fg_X(r); }); } // W the twin
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r07() { CX L; CX &r = L; g_l = new CL([r] { fg_X(r); }); } // C the lambda copies
void r08() { CX L; int const &r = L.m_n; g_f = ^{ fg_Use(&r); }; } // W a reference to a part
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r09() { CX L; CX *q = &L; g_f = ^{ fg_X(*q); }; } // W a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r10() { CX L; CX &r = L; ^{ fg_X(r); }(); } // C a reference, on the spot
void r11() { int L = 1; int &r = L; ^{ g_p = &r; }(); } // W a reference, kept by the body
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r12() { int L = 1; ^{ g_p = &L; }(); } // W the address of its copy
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r13() { CX L; auto l = [&] { return (FB)^{ fg_X(L); }; }; g_f = l(); } // W a block in a lambda [&]: the same object
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r14() { CX L; auto l = [&] { g_f = ^{ fg_X(L); }; }; l(); } // W the same, kept there
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r15() { CX L; [&] { g_f = ^{ fg_X(L); }; }(); } // W on the spot
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r16() { CX L; auto l = [L] { g_f = ^{ fg_X(L); }; }; l(); } // C a block in a lambda [L]: a copy
void r17() { CX L; auto l = [&r = L] { g_f = ^{ fg_X(r); }; }; l(); } // W [&r = L]
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r18() { CX L; auto l = [&] { g_l = new CL([&] { fg_X(L); }); }; l(); } // W the lambda twin
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r19() { CX L; auto l = [&] { g_l = new CL([L] { fg_X(L); }); }; l(); } // C the lambda twin that copies
void r20() { int L = 1; auto l = [&] { ^{ g_p = &L; }(); }; l(); } // W a block on the spot in a lambda [&]
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r21() { int L = 1; auto l = [&] { return ^{ return &L; }(); }; g_p = l(); } // W returned out of both
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r22() { CX L; ^{ g_l = new CL([&] { fg_X(L); }); }(); } // W a lambda [&] in a block on the spot: refers to the block's copy
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r23() { CX L; ^{ g_l = new CL([=] { fg_X(L); }); }(); } // C a copy of the copy
void r24() { CX L; g_f = ^{ auto l = [&] { fg_X(L); }; l(); }; } // C in place in a block that leaves
void r25() { CX L; g_f = ^{ g_l = new CL([&] { fg_X(L); }); }; } // C, but it is one: the address of a block's own copy, where the block leaves (as of a closure)
void r26() { CX L; CX &r = L; ^{ g_l = new CL([&] { fg_X(r); }); }(); } // W by the reference
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r27() { __block CX L; g_f = ^{ fg_X(L); }; } // C moved with the block
void r28() { __block int L = 1; ^{ g_p = &L; }(); } // W the variable itself
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r29() { __block int L = 1; g_f = ^{ L = 2; }; g_p = &L; } // W the address of a `__block` variable
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r30() { __block int L = 1; int const *q = &L; g_f = ^{ fg_Use(q); }; } // W the address of a __block variable that has not moved
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r31() { __block int L = 1; int &r = L; g_f = ^{ fg_Use(&r); }; } // W a reference to one
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r32() { __block CX L; int const *q = &L.m_n; g_f = ^{ fg_X(L); fg_Use(q); }; } // W a view into one
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r33() { COw P = fg_Ow(); g_f = ^{ (void)P->m_n; }; } // C a share of its own
void r34() { COw P = fg_Ow(); COw &r = P; g_f = ^{ (void)r->m_n; }; } // W a reference to the share
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'P' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r35() { COw P = fg_Ow(); auto l = [&] { g_f = ^{ (void)P->m_n; }; }; l(); } // W the share by [&]
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'P' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r36() { COw P = fg_Ow(); g_l = new CL([P] { (void)P->m_n; }); } // C the twin
void r37() { CX L; FB f = ^{ fg_X(L); }; g_f = f; } // C by a local
void r38() { int L = 1; int const *q = &L; g_f = ^{ ^{ fg_Use(q); }(); }; } // W a block in a block
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r39() { CX L; CX &r = L; g_f = ^{ ^{ fg_X(r); }(); }; } // W a reference in a block in a block
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void r40() { CX L; g_f = ^{ ^{ fg_X(L); }(); }; } // C a copy of the copy
struct CT1 { int m_n; CX m_x; FB m_f;
void t1() { g_f = ^{ m_n = 2; }; } // (not asked, as of a closure) this, kept
void t2() { g_l = new CL([this] { m_n = 2; }); } // (not asked, as of a closure) its lambda twin
void t3() { ^{ m_n = 2; }(); } // C
void t4() { [&] { g_f = ^{ m_n = 2; }; }(); } // (not asked, as of a closure) this, by a lambda
void t5() const { g_f = ^{ fg_Use(&m_n); }; } // (not asked yet of a block) this to const
void t6() const { g_l = new CL([this] { fg_Use(&m_n); }); } // W the twin: the object of a const member function
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 't6' is const, by which callers trust that the object it is called on isn't kept beyond the call{{.*}}
};
void t7() { CT1 L; g_f = ^{ fg_X(L.m_x); }; } // C a copy of the object
void t8(CX const &_r) { g_f = ^{ fg_X(_r); }; } // W a parameter by reference: the same object
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void t9(CX const &_r) { g_l = new CL([_r] { fg_X(_r); }); } // C the lambda's is a copy
void t10(CX _x) { g_f = ^{ fg_X(_x); }; } // C a parameter by value: a copy
void t11(CX const &_r) { auto l = [&] { g_f = ^{ fg_X(_r); }; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void t12(CX _x) { auto l = [&] { g_f = ^{ fg_X(_x); }; }; l(); } // W the parameter by [&]
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_x' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where {{.*}}
void t13(CX const *_p) { g_f = ^{ fg_X(*_p); }; } // W a pointer to const
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be rea{{.*}}
namespace NOwners {
struct CObj { int m_n; void f_Run() const; };
template <typename T> struct TCSharedPointer { TCSharedPointer(); TCSharedPointer(TCSharedPointer const &); ~TCSharedPointer(); DMibReturnsPart() T *operator -> () const; private: [[clang::annotate("malterlib-owned-part")]] T *mp_p; };
template <typename T> struct TCUniquePointer { TCUniquePointer(); TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); DMibReturnsPart() T *operator -> () const; private: [[clang::annotate("malterlib-owned-part")]] T *mp_p; };
void p01() { TCSharedPointer<CObj> P; g_f = ^{ P->f_Run(); }; } // C a share of its own
void p02() { TCSharedPointer<CObj> P; auto l = [&] { g_f = ^{ P->f_Run(); }; }; l(); } // W the owner itself, no share
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'P' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void p03() { TCSharedPointer<CObj> P; auto l = [&] { g_l = new CL([&] { P->f_Run(); }); }; l(); } // W the closure's twin
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'P' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void p04() { TCSharedPointer<CObj> P; auto l = [P] { g_f = ^{ P->f_Run(); }; }; l(); } // C a copy of the closure's copy
void p05() { TCSharedPointer<CObj> P; auto l = [&] { g_f = ^{ g_f = ^{ P->f_Run(); }; }; }; l(); } // W a block in a block in it
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'P' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void p06() { TCSharedPointer<CObj> P; TCSharedPointer<CObj> &r = P; g_f = ^{ r->f_Run(); }; } // W a reference to the owner
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'P' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void p07() { TCUniquePointer<CObj> P; auto l = [&] { g_f = ^{ P->f_Run(); }; }; l(); } // W one that can only be moved, by reference
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'P' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void p08() { __block TCUniquePointer<CObj> P; g_f = ^{ P->f_Run(); }; } // C it moves with the block
void p09() { TCSharedPointer<CObj> P; g_f = ^{ g_l = new CL([&] { P->f_Run(); }); }; } // C, but it is one: a closure that refers to the block's copy
void p10() { TCSharedPointer<CObj> P; g_f = ^{ g_l = new CL([P] { P->f_Run(); }); }; } // C a copy of the block's copy
void p11() { TCSharedPointer<CObj> P; int const *q = &P->m_n; auto l = [&] { g_f = ^{ P->f_Run(); fg_Use(q); }; }; l(); } // W the pointer and the owner themselves
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'P' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:84: warning: 'q' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
struct CThis { TCSharedPointer<CObj> m_P; void f() { g_f = ^{ m_P->f_Run(); }; } void g() { g_l = new CL([this] { m_P->f_Run(); }); } }; // C by `this`, as of a closure
} // namespace NOwners
// A block that a closure in place returns.
namespace NReturned {
void a01() { CX L; ([&] { return (FB)^{ fg_X(L); }; }())(); } // C called at once
void c01() { CX L; ([&] { return [&] { fg_X(L); }; }())(); } // C
void a02() { CX L; auto l = [&] { return (FB)^{ fg_X(L); }; }; l()(); } // C
void a03() { CX L; auto l = [&] { return (FB)^{ fg_X(L); }; }; g_f = l(); } // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a04() { CX L; auto l = [&] { return (FB)^{ fg_X(L); }; }; l()(); g_f = l(); } // W by one of its calls
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a05() { ([&] { int m = 1; int const *q = &m; return (FB)^{ fg_Use(q); }; }())(); } // W a local of the closure, which has ended
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'm' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a06() { ([&] { CX m; CX &r = m; return (FB)^{ fg_X(r); }; }())(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a07() { FB f; { CX L; auto l = [&] { return (FB)^{ fg_X(L); }; }; f = l(); } f(); } // W held by one that outlives it
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but what refers to it is kept here in 'f', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
void a08() { CX L; auto l = [&] { return (FB)^{ fg_X(L); }; }; FB f = l(); f(); } // C
void a09() { CX L; auto l = [&] { return (FB)^{ fg_X(L); }; }; fg_RunB(l()); } // C
void a10() { CX L; auto l = [&] { FB f = ^{ fg_X(L); }; return f; }; l()(); } // C, but reported: by a local of the closure, which is not followed
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a11() { CX L; auto k = [&] { return [&] { return (FB)^{ fg_X(L); }; }(); }; k()(); } // C out of two
FB a12() { CX L; auto l = [&] { return (FB)^{ fg_X(L); }; }; return l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a13() { ([&](CX _x) { return (FB)^{ fg_X(_x); }; }(CX()))(); } // C a copy of the parameter
void a14() { ([&](CX const &_x) { return (FB)^{ fg_X(_x); }; }(CX()))(); } // C, but reported: a temporary that lives as long
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
} // namespace NReturned
// A block that is the value of a statement expression, and a closure.
void b07(CO *o) { int L = 1; int const *q = &L; g_f = ({ ^{ USE; }; }); } // W a statement expression gives it
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b08(CO *o) { int L = 1; int const *q = &L; FB f = ^{ USE; }; g_f = ({ f; }); } // W a statement expression gives a name of it
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b09(CO *o) { int L = 1; int const *q = &L; FB f = ^{ USE; }; g_f = ({ A: f; }); } // W the same with a label
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b10(CO *o) { int L = 1; int const *q = &L; fg_ExtB(({ int k = 1; ^{ USE; }; })); } // W the same given on
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b11(CO *o) { int L = 1; int const *q = &L; FB f = ({ ^{ USE; }; }); f(); } // C the same into a local that stays
void b12(CO *o) { int L = 1; int const *q = &L; FB f = ({ ^{ USE; }; }); g_f = f; } // W the same into a local that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void b13(CO *o) { int L = 1; int const *q = &L; ({ ^{ USE; }; })(); } // C called in it
void a01() { int L = 1; int const *q = &L; g_l = new CL([=] { USE; }); } // W the lambda alone
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a02() { int L = 1; int const *q = &L; g_l = new CL(({ [=] { USE; }; })); } // W twin of b07
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a03() { int L = 1; int const *q = &L; auto f = [=] { USE; }; g_l = new CL(({ f; })); } // W twin of b08
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a04() { int L = 1; int const *q = &L; auto f = ({ [=] { USE; }; }); g_l = new CL(f); } // W twin of b12
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
#define dONCE(f) ({ FB _t = (f); _t; })
void a05() { int L = 1; int const *q = &L; g_f = dONCE(^{ USE; }); } // W as a macro makes it
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a06() { int L = 1; int const *q = &L; fg_ExtB(dONCE(^{ USE; })); } // W the same given on
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a07() { int L = 1; int const *q = &L; fg_RunB(dONCE(^{ USE; })); } // C to one that runs it
void a08(CO *o) { int L = 1; int const *q = &L; o.Prop = dONCE(^{ USE; }); } // W a property
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a09(CO *o) { int L = 1; int const *q = &L; if (g_b) ^{ USE; }; } // C a statement of its own
