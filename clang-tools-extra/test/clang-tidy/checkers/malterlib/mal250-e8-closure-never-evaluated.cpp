// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// DEFINITION-2 0.4.4: what is written in an operand that isn't evaluated never runs and isn't judged, a closure in it
// neither, called there or not. A lambda in a `decltype` is code all the same: its type can be used elsewhere (0.4.1).
// Marks: // W wrong, // C correct.
#include "malterlib-actor-phase.h"
typedef char const *TV;
void fg_Need(DMibStaticStorage TV _p);
template <typename F> int fg_Call(F _f) { _f(); return 0; }
void c01(TV _p) { __builtin_assume(([&] { auto l = [&] { fg_Need(_p); }; l(); }(), true)); } // C
void c02() { __builtin_assume(([] { auto l = [] { char L; fg_Need(&L); }; l(); }(), true)); } // C
void c03(TV _p) { (void)sizeof([&] { fg_Need(_p); }); } // C
void c04(TV _p) { (void)noexcept(fg_Call([&] { fg_Need(_p); })); } // C
void c05(TV _p) { [[assume(([&] { auto l = [&] { fg_Need(_p); }; l(); }(), true))]]; } // C
void c06(TV _p) { __builtin_assume(([&] { ^{ fg_Need(_p); }(); }(), true)); } // C
void c07(TV _p) { (void)__builtin_constant_p(([&] { auto l = [&] { fg_Need(_p); }; l(); return 0; }())); } // C
void w01() { decltype([] { char L; auto l = [&] { fg_Need(&L); }; l(); }) f; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w02(TV _p) { [&] { auto l = [&] { fg_Need(_p); }; l(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w03(TV _p) { __builtin_assume(_p != nullptr); auto l = [&] { fg_Need(_p); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w06(TV _p) { int n = 2; (void)sizeof(int[([&]() -> int { auto l = [&] { fg_Need(_p); }; l(); return 0; }(), n)]); } // W a variable-length array's size is evaluated
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'w06' is not analysed by the malterlib checks because it uses a variably modified typ{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
using CF = decltype([] { char L; fg_Need(&L); }); // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w04() { CF()(); }
void w05() { (void)sizeof(decltype([] { char L; fg_Need(&L); })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
