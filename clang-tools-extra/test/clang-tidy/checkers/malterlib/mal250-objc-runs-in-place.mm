// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -fobjc-exceptions -I %S/Inputs

// DMibRunsGivenFunctionInPlace on a block parameter, of a method too, is verified in the body as on any callable; a block that is
// called there or run in place is part of that body. W: reported; C: clean.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#define RUNS DMibRunsGivenFunctionInPlace
void (^g_f)(); void (*g_q)(); void fg_ExtB(void (^_f)()); void fg_ExtQ(void (*_f)()); void fg_RunB(RUNS void (^_f)()); void fg_RunQ(RUNS void (*_f)());
struct CA { void *m_p; template <typename F> CA(F const &_f) : m_p(new F(_f)) { } void operator () () const; }; void fg_ExtA(CA const &_f); void *g_a; void fg_RunA(RUNS CA const &_f);
void r01(RUNS void (^_f)()) { _f(); } // C
void r02(RUNS void (^_f)()) { g_f = _f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'r02' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void r03(RUNS void (^_f)()) { if (_f) _f(); } // C
void r04(RUNS void (^_f)()) { fg_RunB(_f); } // C
void r05(RUNS void (^_f)()) { fg_ExtB(_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'r05' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void (^r06(RUNS void (^_f)()))() { return _f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'r06' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void r07(RUNS void (^_f)()) { ^{ _f(); }(); } // C
void r08(RUNS void (^_f)()) { g_f = ^{ _f(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'r08' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void r09(RUNS void (^_f)()) { fg_RunB(^{ _f(); }); } // C
void r10(RUNS void (^_f)()) { [&] { _f(); }(); } // C
void r11(RUNS void (^_f)()) { void (^f)() = _f; f(); } // W a function pointer's copy is reported too
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'r11' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void r12(RUNS void (^_f)()) { void (^f)() = ^{ _f(); }; f(); } // C
void q01(RUNS void (*_f)()) { _f(); } // C
void q02(RUNS void (*_f)()) { g_q = _f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'q02' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void q03(RUNS void (*_f)()) { if (_f) _f(); } // C
void q04(RUNS void (*_f)()) { fg_RunQ(_f); } // C
void q05(RUNS void (*_f)()) { fg_ExtQ(_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'q05' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void (*q06(RUNS void (*_f)()))() { return _f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'q06' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void q07(RUNS void (*_f)()) { [_f] { _f(); }(); } // C
void q08(RUNS void (*_f)()) { g_a = new CA([_f] { _f(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'q08' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void q10(RUNS void (*_f)()) { [&] { _f(); }(); } // C
void q11(RUNS void (*_f)()) { void (*f)() = _f; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'q11' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void q12(RUNS void (*_f)()) { auto f = [_f] { _f(); }; f(); } // C
void a02(RUNS CA const &_f) { g_a = new CA(_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'a02' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void a05(RUNS CA const &_f) { fg_ExtA(_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'a05' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
typedef void (^FB)(); __attribute__((objc_root_class)) @interface CO - (void)m1:(FB) RUNS _f; - (void)m2:(FB) RUNS _f; - (void)m3:(FB) RUNS _f; - (void)m4:(FB) RUNS _f; - (void)m5:(FB)_f; - (void)m6:(FB) RUNS _f; @end
@protocol PR - (void)p1:(FB) RUNS _f; @end
@interface CO2 : CO <PR> - (void)p1:(FB)_f; @end
@implementation CO
- (void)m1:(FB)_f { _f(); } // C
- (void)m2:(FB)_f { g_f = _f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm2:' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
- (void)m3:(FB)_f { [self m1:_f]; fg_RunB(_f); } // C
- (void)m4:(FB)_f { [self m5:_f]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm4:' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
- (void)m5:(FB)_f { g_f = _f; } // C it says nothing
- (void)m6:(FB)_f { ^{ _f(); }(); [self m1:^{ _f(); }]; [&] { _f(); }(); } // C
@end
@implementation CO2
- (void)p1:(FB)_f { g_f = _f; } // W declared in the protocol
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'p1:' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
- (void)m2:(FB)_f { g_f = _f; } // W an override
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm2:' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
@end
void r13(RUNS void (^_f)()) { ^{ g_f = _f; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'r13' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void r14(RUNS void (^_f)()) { ^{ ^{ _f(); }(); }(); } // C
void r15(RUNS void (^_f)()) { ^{ g_f = ^{ _f(); }; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'r15' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void r16(CO *_o, RUNS void (^_f)()) { [_o m1:_f]; } // C
void r17(CO *_o, RUNS void (^_f)()) { [_o m5:_f]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'r17' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
void r18(CO *_o, RUNS void (^_f)()) { [_o m1:^{ _f(); }]; } // C
void r19(RUNS void (^ const &_f)()) { ^{ _f(); }(); _f(); } // C
void r20(RUNS void (^ const &_f)()) { ^{ g_f = _f; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'r20' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_f' can be kept here or called after it{{.*}}
