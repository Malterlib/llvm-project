// Closures that each call the two before them: a call is reached on a number of ways that grows exponentially with
// them, and is one use of the closure it runs (closureUses). 80 of them took hundreds of GB.
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not='{{warning|error}}:'
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
thread_local int t_Value;
int *g_pKept;

void fg_StaysLocal() {
  int *p = &t_Value;
  auto f0 = [&](int _a) { ++*p; };
  auto f1 = [&](int _a) { if (_a > 1) f0(_a - 1); };
  auto f2 = [&](int _a) { if (_a > 2) { f1(_a - 1); f0(2); } };
  auto f3 = [&](int _a) { if (_a > 3) { f2(_a - 1); f1(2); } };
  auto f4 = [&](int _a) { if (_a > 4) { f3(_a - 1); f2(2); } };
  auto f5 = [&](int _a) { if (_a > 5) { f4(_a - 1); f3(2); } };
  auto f6 = [&](int _a) { if (_a > 6) { f5(_a - 1); f4(2); } };
  auto f7 = [&](int _a) { if (_a > 7) { f6(_a - 1); f5(2); } };
  auto f8 = [&](int _a) { if (_a > 8) { f7(_a - 1); f6(2); } };
  auto f9 = [&](int _a) { if (_a > 9) { f8(_a - 1); f7(2); } };
  auto f10 = [&](int _a) { if (_a > 10) { f9(_a - 1); f8(2); } };
  auto f11 = [&](int _a) { if (_a > 11) { f10(_a - 1); f9(2); } };
  auto f12 = [&](int _a) { if (_a > 12) { f11(_a - 1); f10(2); } };
  auto f13 = [&](int _a) { if (_a > 13) { f12(_a - 1); f11(2); } };
  auto f14 = [&](int _a) { if (_a > 14) { f13(_a - 1); f12(2); } };
  auto f15 = [&](int _a) { if (_a > 15) { f14(_a - 1); f13(2); } };
  auto f16 = [&](int _a) { if (_a > 16) { f15(_a - 1); f14(2); } };
  auto f17 = [&](int _a) { if (_a > 17) { f16(_a - 1); f15(2); } };
  auto f18 = [&](int _a) { if (_a > 18) { f17(_a - 1); f16(2); } };
  auto f19 = [&](int _a) { if (_a > 19) { f18(_a - 1); f17(2); } };
  auto f20 = [&](int _a) { if (_a > 20) { f19(_a - 1); f18(2); } };
  auto f21 = [&](int _a) { if (_a > 21) { f20(_a - 1); f19(2); } };
  auto f22 = [&](int _a) { if (_a > 22) { f21(_a - 1); f20(2); } };
  auto f23 = [&](int _a) { if (_a > 23) { f22(_a - 1); f21(2); } };
  auto f24 = [&](int _a) { if (_a > 24) { f23(_a - 1); f22(2); } };
  auto f25 = [&](int _a) { if (_a > 25) { f24(_a - 1); f23(2); } };
  auto f26 = [&](int _a) { if (_a > 26) { f25(_a - 1); f24(2); } };
  auto f27 = [&](int _a) { if (_a > 27) { f26(_a - 1); f25(2); } };
  auto f28 = [&](int _a) { if (_a > 28) { f27(_a - 1); f26(2); } };
  auto f29 = [&](int _a) { if (_a > 29) { f28(_a - 1); f27(2); } };
  auto f30 = [&](int _a) { if (_a > 30) { f29(_a - 1); f28(2); } };
  auto f31 = [&](int _a) { if (_a > 31) { f30(_a - 1); f29(2); } };
  f31(3);
}
void fg_Assigns() {
  int *p = nullptr;
  auto f0 = [&](int _a) { p = &t_Value; };
  auto f1 = [&](int _a) { if (_a > 1) f0(_a - 1); };
  auto f2 = [&](int _a) { if (_a > 2) { f1(_a - 1); f0(2); } };
  auto f3 = [&](int _a) { if (_a > 3) { f2(_a - 1); f1(2); } };
  auto f4 = [&](int _a) { if (_a > 4) { f3(_a - 1); f2(2); } };
  auto f5 = [&](int _a) { if (_a > 5) { f4(_a - 1); f3(2); } };
  auto f6 = [&](int _a) { if (_a > 6) { f5(_a - 1); f4(2); } };
  auto f7 = [&](int _a) { if (_a > 7) { f6(_a - 1); f5(2); } };
  auto f8 = [&](int _a) { if (_a > 8) { f7(_a - 1); f6(2); } };
  auto f9 = [&](int _a) { if (_a > 9) { f8(_a - 1); f7(2); } };
  auto f10 = [&](int _a) { if (_a > 10) { f9(_a - 1); f8(2); } };
  auto f11 = [&](int _a) { if (_a > 11) { f10(_a - 1); f9(2); } };
  auto f12 = [&](int _a) { if (_a > 12) { f11(_a - 1); f10(2); } };
  auto f13 = [&](int _a) { if (_a > 13) { f12(_a - 1); f11(2); } };
  auto f14 = [&](int _a) { if (_a > 14) { f13(_a - 1); f12(2); } };
  auto f15 = [&](int _a) { if (_a > 15) { f14(_a - 1); f13(2); } };
  auto f16 = [&](int _a) { if (_a > 16) { f15(_a - 1); f14(2); } };
  auto f17 = [&](int _a) { if (_a > 17) { f16(_a - 1); f15(2); } };
  auto f18 = [&](int _a) { if (_a > 18) { f17(_a - 1); f16(2); } };
  auto f19 = [&](int _a) { if (_a > 19) { f18(_a - 1); f17(2); } };
  auto f20 = [&](int _a) { if (_a > 20) { f19(_a - 1); f18(2); } };
  auto f21 = [&](int _a) { if (_a > 21) { f20(_a - 1); f19(2); } };
  auto f22 = [&](int _a) { if (_a > 22) { f21(_a - 1); f20(2); } };
  auto f23 = [&](int _a) { if (_a > 23) { f22(_a - 1); f21(2); } };
  auto f24 = [&](int _a) { if (_a > 24) { f23(_a - 1); f22(2); } };
  auto f25 = [&](int _a) { if (_a > 25) { f24(_a - 1); f23(2); } };
  auto f26 = [&](int _a) { if (_a > 26) { f25(_a - 1); f24(2); } };
  auto f27 = [&](int _a) { if (_a > 27) { f26(_a - 1); f25(2); } };
  auto f28 = [&](int _a) { if (_a > 28) { f27(_a - 1); f26(2); } };
  auto f29 = [&](int _a) { if (_a > 29) { f28(_a - 1); f27(2); } };
  auto f30 = [&](int _a) { if (_a > 30) { f29(_a - 1); f28(2); } };
  auto f31 = [&](int _a) { if (_a > 31) { f30(_a - 1); f29(2); } };
  f31(3);
  g_pKept = p;
  // CHECK: :[[@LINE-1]]:13: warning: a pointer to thread-local data is stored in the variable 'g_pKept'
}
TCFuture<int> fg_Suspends() {
  int *p = &t_Value;
  auto f0 = [&](int _a) { ++*p; };
  auto f1 = [&](int _a) { if (_a > 1) f0(_a - 1); };
  auto f2 = [&](int _a) { if (_a > 2) { f1(_a - 1); f0(2); } };
  auto f3 = [&](int _a) { if (_a > 3) { f2(_a - 1); f1(2); } };
  auto f4 = [&](int _a) { if (_a > 4) { f3(_a - 1); f2(2); } };
  auto f5 = [&](int _a) { if (_a > 5) { f4(_a - 1); f3(2); } };
  auto f6 = [&](int _a) { if (_a > 6) { f5(_a - 1); f4(2); } };
  auto f7 = [&](int _a) { if (_a > 7) { f6(_a - 1); f5(2); } };
  auto f8 = [&](int _a) { if (_a > 8) { f7(_a - 1); f6(2); } };
  auto f9 = [&](int _a) { if (_a > 9) { f8(_a - 1); f7(2); } };
  auto f10 = [&](int _a) { if (_a > 10) { f9(_a - 1); f8(2); } };
  auto f11 = [&](int _a) { if (_a > 11) { f10(_a - 1); f9(2); } };
  auto f12 = [&](int _a) { if (_a > 12) { f11(_a - 1); f10(2); } };
  auto f13 = [&](int _a) { if (_a > 13) { f12(_a - 1); f11(2); } };
  auto f14 = [&](int _a) { if (_a > 14) { f13(_a - 1); f12(2); } };
  auto f15 = [&](int _a) { if (_a > 15) { f14(_a - 1); f13(2); } };
  auto f16 = [&](int _a) { if (_a > 16) { f15(_a - 1); f14(2); } };
  auto f17 = [&](int _a) { if (_a > 17) { f16(_a - 1); f15(2); } };
  auto f18 = [&](int _a) { if (_a > 18) { f17(_a - 1); f16(2); } };
  auto f19 = [&](int _a) { if (_a > 19) { f18(_a - 1); f17(2); } };
  auto f20 = [&](int _a) { if (_a > 20) { f19(_a - 1); f18(2); } };
  auto f21 = [&](int _a) { if (_a > 21) { f20(_a - 1); f19(2); } };
  auto f22 = [&](int _a) { if (_a > 22) { f21(_a - 1); f20(2); } };
  auto f23 = [&](int _a) { if (_a > 23) { f22(_a - 1); f21(2); } };
  auto f24 = [&](int _a) { if (_a > 24) { f23(_a - 1); f22(2); } };
  auto f25 = [&](int _a) { if (_a > 25) { f24(_a - 1); f23(2); } };
  auto f26 = [&](int _a) { if (_a > 26) { f25(_a - 1); f24(2); } };
  auto f27 = [&](int _a) { if (_a > 27) { f26(_a - 1); f25(2); } };
  auto f28 = [&](int _a) { if (_a > 28) { f27(_a - 1); f26(2); } };
  auto f29 = [&](int _a) { if (_a > 29) { f28(_a - 1); f27(2); } };
  auto f30 = [&](int _a) { if (_a > 30) { f29(_a - 1); f28(2); } };
  auto f31 = [&](int _a) { if (_a > 31) { f30(_a - 1); f29(2); } };
  // CHECK: :[[@LINE-32]]:14: warning: a pointer to thread-local data is stored in the capture of 'p'
  co_await fg_Suspend();
  f31(3);
  co_return 0;
}
