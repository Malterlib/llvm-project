// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-capture %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A pointer or reference a closure's coroutine holds beside a copy of the shared, or the moved unique, owner of what it points
// into is kept valid by that owner (R7).
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency;
struct CJob { int m_Value = 0; int m_Other = 0; };
using CShared = NMib::NStorage::TCSharedPointer<CJob>;
DMibReturnsNew CShared fg_Make();
TCFuture<int> fg_Suspend();
void f_1() { CShared pJob = fg_Make(); g_Dispatch / [pValue = &pJob->m_Value, pJob]() -> TCFuture<int> { co_await fg_Suspend(); co_return *pValue; }; } // C [12.5.2]
void f_2() { CShared pJob = fg_Make(); int *pValue = &pJob->m_Value; g_Dispatch / [pValue, pJob]() -> TCFuture<int> { co_await fg_Suspend(); co_return *pValue; }; } // C [12.5.2]
void f_3() { CShared pJob = fg_Make(); g_Dispatch / [&Value = pJob->m_Value, pJob]() -> TCFuture<int> { co_await fg_Suspend(); co_return Value; }; } // C [12.5.2] a reference
void f_21() { CShared pJob = fg_Make(); g_Dispatch / [pValue = &pJob->m_Value]() -> TCFuture<int> { co_await fg_Suspend(); co_return *pValue; }; } // W [12.5.2] no owner
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: a TCFuture coroutine lambda captures 'pValue', which points to 'pJob', but is not called directly where 'pJob' is, so it can run after 'pJob{{.*}}
void f_22() { CShared pJob = fg_Make(); CShared pOther = fg_Make(); g_Dispatch / [pValue = &pJob->m_Value, pOther]() -> TCFuture<int> { co_await fg_Suspend(); co_return *pValue; }; } // W [12.5.2] another object's owner
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: a TCFuture coroutine lambda captures 'pValue', which points to 'pJob', but is not called directly where 'pJob' is, so it can run after 'pJob{{.*}}
void f_23() { CShared pJob = fg_Make(); g_Dispatch / [pValue = &pJob->m_Value, &pJob]() -> TCFuture<int> { co_await fg_Suspend(); co_return *pValue; }; } // W [12.5.2] the owner by reference
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: a TCFuture coroutine lambda captures 'pValue', which points to 'pJob', but is not called directly where 'pJob' is, so it can run after 'pJob{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: a TCFuture coroutine lambda captures 'pJob' by reference but is not called directly where 'pJob' is, so it can run after 'pJob' is gone; cap{{.*}}
