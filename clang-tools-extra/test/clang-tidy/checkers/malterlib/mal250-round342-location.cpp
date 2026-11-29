// RUN: %check_clang_tidy -check-suffix=KEEPS -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 342, keeps-function finding 1: a finding in a function in user code
// is never dropped: its location falls back from the spelling (rejected in a
// system header or token-paste scratch space) to the macro's expansion point,
// then enclosing nodes, then the function (lines marked // W must warn in
// one of the checks).
#include "malterlib-actor-phase.h"
#include "mal250-round342-system.h"
#define DCat(a, b) a##b
struct CRun { TCFuture<int> operator()() const; };
template <typename F> TCFuture<int> fg_Drops(F _f);
DMibKeepsGivenFunction TCFuture<int> fg_SystemMacro(CRun _f) { return fg_Drops(DSysStdMove(_f)); } // W (not reported by b1c229ce66eb)
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:80: warning: 'fg_SystemMacro' is declared to keep the callable it is given (DMibKeepsGivenFunction), bu{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_Pasted(CRun _f) { return fg_Drops(DCat(_, f)); } // W (not reported by b1c229ce66eb)
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:75: warning: 'fg_Pasted' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_PastedCall(CRun _f) { return DCat(_, f)(); } // W (not reported by b1c229ce66eb)
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:70: warning: 'fg_PastedCall' is declared to keep the callable it is given (DMibKeepsGivenFunction), but{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_Plain(CRun _f) { return fg_Drops(_f); } // W
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:74: warning: 'fg_Plain' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f'{{.*}}
struct CDescription { int m_Id = 0; };
void fg_Need(DMibStaticStorage CDescription const *_p);
void fg_StaticMacro() { CDescription Local; DSysStaticTake(&Local); } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:60: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
struct CPlain { int m_Value; };
CPlain g_Shared;
DMibReturnsThreadLocal CPlain *fg_ReturnMacro() { DSysReturn(&g_Shared); } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:62: warning: 'fg_ReturnMacro' is declared to return thread-local data of the thread that calls it (DMib{{.*}}
