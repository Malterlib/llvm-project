// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: old}}" -- -I %S/Inputs

// Assignment 40, fix list 8, A-1 (reviews/audit-keeps-1): a bound actor call whose temporary a reference binds (its
// lifetime extended beyond its full expression) is KEPT, as a bound call stored in a local is, whatever is done with it
// after (the old engine's condition: kept unless a temporary of its full expression); a temporary that isn't extended
// is judged as before (C1 (e)). The same in every form: `auto &&`, `auto const &`, a reference member of an aggregate,
// a structured binding, kept by value in a local.
#include "malterlib-concurrency.h"
using NMib::fg_Move;
struct CRunD { int *m_p; TCFuture<int> operator () () const; };
struct CRunnerD : CActor { TCFuture<int> f_RunKept(DMibKeepsGivenFunction CRunD _f); };
template <typename T> void fg_Detach(T &&_v);
template <typename T> void fg_DetachValue(T _v);
template <typename F> void fg_Store(F &&_f) { (void)_f; }
using CCall = decltype(TCActor<CRunnerD>()(&CRunnerD::f_RunKept, CRunD{}));
struct CHoldRef { CCall &&m_Call; };
struct CHoldConstRef { CCall const &m_Call; };
struct CHoldValue { CCall m_Call; };
int fg_V1(TCActor<CRunnerD> _Actor, DMibKeepsGivenFunction CRunD _f) { auto &&Call = _Actor(&CRunnerD::f_RunKept, fg_Move(_f)); fg_DetachValue(fg_Move(Call)); return 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:115: warning: 'fg_V1' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:115: warning: 'fg_V1' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
int fg_V2(TCActor<CRunnerD> _Actor, DMibKeepsGivenFunction CRunD _f) { auto const &Call = _Actor(&CRunnerD::f_RunKept, fg_Move(_f)); fg_DetachValue(Call); return 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:120: warning: 'fg_V2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:120: warning: 'fg_V2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
int fg_V3(TCActor<CRunnerD> _Actor, DMibKeepsGivenFunction CRunD _f) { CHoldRef Hold{_Actor(&CRunnerD::f_RunKept, fg_Move(_f))}; fg_DetachValue(fg_Move(Hold.m_Call)); return 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:115: warning: 'fg_V3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:115: warning: 'fg_V3' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
int fg_V4(TCActor<CRunnerD> _Actor, DMibKeepsGivenFunction CRunD _f) { CHoldConstRef Hold{_Actor(&CRunnerD::f_RunKept, fg_Move(_f))}; fg_DetachValue(Hold.m_Call); return 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:120: warning: 'fg_V4' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:120: warning: 'fg_V4' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
int fg_V5(TCActor<CRunnerD> _Actor, DMibKeepsGivenFunction CRunD _f) { auto &&[Call] = CHoldValue{_Actor(&CRunnerD::f_RunKept, fg_Move(_f))}; fg_DetachValue(fg_Move(Call)); return 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:128: warning: 'fg_V5' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:128: warning: 'fg_V5' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
int fg_V6(TCActor<CRunnerD> _Actor, DMibKeepsGivenFunction CRunD _f) { auto &&Call = _Actor(&CRunnerD::f_RunKept, fg_Move(_f)); (void)Call; return 0; } // W (kept, unused: as the old engine)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:115: warning: 'fg_V6' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:115: warning: 'fg_V6' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
int fg_V7(TCActor<CRunnerD> _Actor, DMibKeepsGivenFunction CRunD _f) { auto &&Call = _Actor(&CRunnerD::f_RunKept, fg_Move(_f)); fg_Store(Call); return 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:115: warning: 'fg_V7' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:115: warning: 'fg_V7' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
int fg_V8(TCActor<CRunnerD> _Actor, DMibKeepsGivenFunction CRunD _f) { auto &&Call = _Actor(&CRunnerD::f_RunKept, fg_Move(_f)); fg_Detach(fg_Move(Call)); return 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:115: warning: 'fg_V8' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:115: warning: 'fg_V8' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
int fg_V9(TCActor<CRunnerD> _Actor, DMibKeepsGivenFunction CRunD _f) { fg_DetachValue(_Actor(&CRunnerD::f_RunKept, fg_Move(_f))); return 0; } // C (a temporary of its full expression: C1 (e), a shared gap the audit names)
TCFuture<int> fg_V10(TCActor<CRunnerD> _Actor, DMibKeepsGivenFunction CRunD _f) { auto &&Call = _Actor(&CRunnerD::f_RunKept, fg_Move(_f)); co_return co_await fg_Move(Call); } // W (kept: as the old engine; correct by meaning)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:126: warning: 'fg_V10' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' c{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:126: warning: 'fg_V10' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' c{{.*}}
int fg_V11(TCActor<CRunnerD> _Actor, DMibKeepsGivenFunction CRunD _f) { CCall Call = _Actor(&CRunnerD::f_RunKept, fg_Move(_f)); fg_DetachValue(fg_Move(Call)); return 0; } // W (a local)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:115: warning: 'fg_V11' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' c{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:115: warning: 'fg_V11' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' c{{.*}}
