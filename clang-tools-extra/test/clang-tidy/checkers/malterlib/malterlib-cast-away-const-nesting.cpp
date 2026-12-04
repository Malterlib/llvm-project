// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Fix list 7 of Assignment 39: the check's walks enter each expression once in a declaration's code, a type without
// a location once in each state, a parameter once: nodes that are children of several (an awaited operand is the
// co_await's operand and inside its awaiter; a default argument's expression is in each use; a type names others as a
// DAG; a lambda's parameters are met from its expression and its type) nested 60 deep used to take exponential time.
// Each cast is reported once.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Id(int _Value);
int const *fg_P();
int *fg_Q();
TCFuture<int> fg_IdP(int *_p);
TCFuture<int> fg_NestedAwaits() { co_return co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_Id(co_await fg_IdP(const_cast<int *>(fg_P())))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))); }
// CHECK-MESSAGES: :[[@LINE-1]]:961: warning: const is taken away here from what 'fg_P' returns, which isn't declared to be a part of wh{{.*}}
int *fg_NestedConditionals() { return (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: (fg_Q() ?: const_cast<int *>(fg_P()))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))); }
// CHECK-MESSAGES: :[[@LINE-1]]:699: warning: const is taken away here from what 'fg_P' returns, which isn't declared to be a part of wh{{.*}}
int fg_Chain0(int *_p = const_cast<int *>(fg_P()));
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: const is taken away here from what 'fg_P' returns, which isn't declared to be a part of wh{{.*}}
int fg_Chain1(int = fg_Chain0() + fg_Chain0());
int fg_Chain2(int = fg_Chain1() + fg_Chain1());
int fg_Chain3(int = fg_Chain2() + fg_Chain2());
int fg_Chain4(int = fg_Chain3() + fg_Chain3());
int fg_Chain5(int = fg_Chain4() + fg_Chain4());
int fg_Chain6(int = fg_Chain5() + fg_Chain5());
int fg_Chain7(int = fg_Chain6() + fg_Chain6());
int fg_Chain8(int = fg_Chain7() + fg_Chain7());
int fg_Chain9(int = fg_Chain8() + fg_Chain8());
int fg_Chain10(int = fg_Chain9() + fg_Chain9());
int fg_Chain11(int = fg_Chain10() + fg_Chain10());
int fg_Chain12(int = fg_Chain11() + fg_Chain11());
int fg_Chain13(int = fg_Chain12() + fg_Chain12());
int fg_Chain14(int = fg_Chain13() + fg_Chain13());
int fg_Chain15(int = fg_Chain14() + fg_Chain14());
int fg_Chain16(int = fg_Chain15() + fg_Chain15());
int fg_Chain17(int = fg_Chain16() + fg_Chain16());
int fg_Chain18(int = fg_Chain17() + fg_Chain17());
int fg_Chain19(int = fg_Chain18() + fg_Chain18());
int fg_Chain20(int = fg_Chain19() + fg_Chain19());
int fg_Chain21(int = fg_Chain20() + fg_Chain20());
int fg_Chain22(int = fg_Chain21() + fg_Chain21());
int fg_Chain23(int = fg_Chain22() + fg_Chain22());
int fg_Chain24(int = fg_Chain23() + fg_Chain23());
int fg_Chain25(int = fg_Chain24() + fg_Chain24());
int fg_Chain26(int = fg_Chain25() + fg_Chain25());
int fg_Chain27(int = fg_Chain26() + fg_Chain26());
int fg_Chain28(int = fg_Chain27() + fg_Chain27());
int fg_Chain29(int = fg_Chain28() + fg_Chain28());
int fg_Chain30(int = fg_Chain29() + fg_Chain29());
int fg_Chain31(int = fg_Chain30() + fg_Chain30());
int fg_Chain32(int = fg_Chain31() + fg_Chain31());
int fg_Chain33(int = fg_Chain32() + fg_Chain32());
int fg_Chain34(int = fg_Chain33() + fg_Chain33());
int fg_Chain35(int = fg_Chain34() + fg_Chain34());
int fg_Chain36(int = fg_Chain35() + fg_Chain35());
int fg_Chain37(int = fg_Chain36() + fg_Chain36());
int fg_Chain38(int = fg_Chain37() + fg_Chain37());
int fg_Chain39(int = fg_Chain38() + fg_Chain38());
int fg_Chain40(int = fg_Chain39() + fg_Chain39());
int fg_UseChain() { return fg_Chain40(); }
int *fg_NestedLambdaDefaults() { return [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = [](int *_p = const_cast<int *>(fg_P())) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr)) { return _p; }(nullptr); }
// CHECK-MESSAGES: :[[@LINE-1]]:197: warning: const is taken away here from what 'fg_P' returns, which isn't declared to be a part of wh{{.*}}
using FLeft0 = void (*)();
using FLeft1 = FLeft0 (*)(FLeft0, FLeft0);
using FLeft2 = FLeft1 (*)(FLeft1, FLeft1);
using FLeft3 = FLeft2 (*)(FLeft2, FLeft2);
using FLeft4 = FLeft3 (*)(FLeft3, FLeft3);
using FLeft5 = FLeft4 (*)(FLeft4, FLeft4);
using FLeft6 = FLeft5 (*)(FLeft5, FLeft5);
using FLeft7 = FLeft6 (*)(FLeft6, FLeft6);
using FLeft8 = FLeft7 (*)(FLeft7, FLeft7);
using FLeft9 = FLeft8 (*)(FLeft8, FLeft8);
using FLeft10 = FLeft9 (*)(FLeft9, FLeft9);
using FLeft11 = FLeft10 (*)(FLeft10, FLeft10);
using FLeft12 = FLeft11 (*)(FLeft11, FLeft11);
using FLeft13 = FLeft12 (*)(FLeft12, FLeft12);
using FLeft14 = FLeft13 (*)(FLeft13, FLeft13);
using FLeft15 = FLeft14 (*)(FLeft14, FLeft14);
using FLeft16 = FLeft15 (*)(FLeft15, FLeft15);
using FLeft17 = FLeft16 (*)(FLeft16, FLeft16);
using FLeft18 = FLeft17 (*)(FLeft17, FLeft17);
using FLeft19 = FLeft18 (*)(FLeft18, FLeft18);
using FLeft20 = FLeft19 (*)(FLeft19, FLeft19);
using FLeft21 = FLeft20 (*)(FLeft20, FLeft20);
using FLeft22 = FLeft21 (*)(FLeft21, FLeft21);
using FLeft23 = FLeft22 (*)(FLeft22, FLeft22);
using FLeft24 = FLeft23 (*)(FLeft23, FLeft23);
using FLeft25 = FLeft24 (*)(FLeft24, FLeft24);
using FLeft26 = FLeft25 (*)(FLeft25, FLeft25);
using FLeft27 = FLeft26 (*)(FLeft26, FLeft26);
using FLeft28 = FLeft27 (*)(FLeft27, FLeft27);
using FLeft29 = FLeft28 (*)(FLeft28, FLeft28);
using FLeft30 = FLeft29 (*)(FLeft29, FLeft29);
using FLeft31 = FLeft30 (*)(FLeft30, FLeft30);
using FLeft32 = FLeft31 (*)(FLeft31, FLeft31);
using FLeft33 = FLeft32 (*)(FLeft32, FLeft32);
using FLeft34 = FLeft33 (*)(FLeft33, FLeft33);
using FLeft35 = FLeft34 (*)(FLeft34, FLeft34);
using FLeft36 = FLeft35 (*)(FLeft35, FLeft35);
using FLeft37 = FLeft36 (*)(FLeft36, FLeft36);
using FLeft38 = FLeft37 (*)(FLeft37, FLeft37);
using FLeft39 = FLeft38 (*)(FLeft38, FLeft38);
using FLeft40 = FLeft39 (*)(FLeft39, FLeft39);
template <typename F> void fg_Take(F _f) { (void)const_cast<int *>(fg_P()); }
void fg_UseType() { fg_Take(FLeft40{}); }
