// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-coroutine-lambda-call,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The address of a callable parameter stored in a member of a local object that only a closure in place reads is reported (the
// stated limit 13.1.4): the object's uses aren't followed. The callable itself, read by such a closure, is in place.
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using FGet = NMib::NFunction::TCFunction<int ()>;
struct COptions { FGet const *m_pfGet = nullptr; int m_n = 0; };
int f_1(DMibRunsGivenFunctionInPlace FGet const &_fGet) { COptions Options; Options.m_pfGet = &_fGet; auto f = [&] { return (*Options.m_pfGet)(); }; return f(); } // W [6.8.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:95: warning: 'f_1' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_fGet' can be kept here or ca{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:95: warning: 'f_1' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_fGet' can be kept here or ca{{.*}}
int f_2(DMibRunsGivenFunctionInPlace FGet const &_fGet) { COptions Options{&_fGet, 1}; return [&] { return (*Options.m_pfGet)(); }(); } // W [6.8.2] by the aggregate
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:76: warning: 'f_2' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_fGet' can be kept here or ca{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:76: warning: 'f_2' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace), but '_fGet' can be kept here or ca{{.*}}
int f_3(DMibRunsGivenFunctionInPlace FGet const &_fGet) { COptions Options; auto f = [&] { return _fGet() + Options.m_n; }; return f(); } // C [6.8.1] the callable itself
