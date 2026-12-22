// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter,malterlib-coroutine-reference-capture,malterlib-coroutine-unsafe-this,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// A function that isn't listed MAY give back what it is given, by its type. That is only added to what else is known of the call:
// that it reads, changes and keeps what it is given stays, as for its twin that gives nothing. Marks: // W wrong, // C correct, a line without one as it is reported.
#include "malterlib-concurrency.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; TCFuture<int> fg_Work(); TCFuture<int> fg_Suspend(); bool fg_B();
struct CJob { int m_Result = 0; }; TCSharedPointer<CJob> fg_MakeJob(); CJob *fg_AnyJob();
int *&fg_Repoint(int *&_p); int *&fg_RepointN(int *&_p) noexcept; void fg_RepointV(int *&_p); struct CTl { static int *&fs_Repoint(int *&_p); static TCSharedPointer<CJob> &&fs_Other(TCSharedPointer<CJob> &_p); }; CJob *&fg_NextJob(CJob *&_p); void fg_NextJobV(CJob *&_p);
TCSharedPointer<CJob> &&fg_Other(TCSharedPointer<CJob> &_p); TCSharedPointer<CJob> &fg_Swapped(TCSharedPointer<CJob> &_p); TCSharedPointer<CJob> fg_OtherV(TCSharedPointer<CJob> &_p);
TCFuture<int> a01(int *_p) { int L = 0; _p = &L; fg_Repoint(_p); co_await fg_Work(); co_return *_p; } // W it can point it back
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: TCFuture coroutine 'a01' uses '_p' after a suspension, but it takes it as 'int *', wh{{.*}}
TCFuture<int> a02(int *_p) { int L = 0; _p = &L; CTl::fs_Repoint(_p); co_await fg_Work(); co_return *_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: TCFuture coroutine 'a02' uses '_p' after a suspension, but it takes it as 'int *', wh{{.*}}
TCFuture<int> a03(int *_p) { int L = 0; _p = &L; fg_RepointV(_p); co_await fg_Work(); co_return *_p; } // W no result
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: TCFuture coroutine 'a03' uses '_p' after a suspension, but it takes it as 'int *', wh{{.*}}
TCFuture<int> a04(int *_p) { int L = 0; _p = &L; int *q = fg_Repoint(_p); co_await fg_Work(); co_return *q; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: TCFuture coroutine 'a04' uses '_p' after a suspension, but it takes it as 'int *', wh{{.*}}
struct CMoveContext { CMoveContext(TCSharedPointer<CJob> &&_pJob) : m_pJob(static_cast<TCSharedPointer<CJob> &&>(_pJob)) {} TCSharedPointer<CJob> m_pJob; };
TCFuture<int> b01() { auto pJob = fg_MakeJob(); int &Result = pJob->m_Result; return fg_CallSafe([&Result, Context = CMoveContext(fg_Other(pJob))]() -> TCFuture<int> { co_await fg_Work(); co_return Result; }); } // C? a gap: the keeper may be another job, silent for a result by value too
TCFuture<int> b02() { auto pJob = fg_MakeJob(); int &Result = pJob->m_Result; return fg_CallSafe([&Result, pKeep = fg_Other(pJob)]() -> TCFuture<int> { co_await fg_Work(); co_return Result; }); } // C? a gap: the keeper may be another job, silent for a result by value too
TCFuture<int> b03() { auto pJob = fg_MakeJob(); int &Result = pJob->m_Result; return fg_CallSafe([&Result, pKeep = CTl::fs_Other(pJob)]() -> TCFuture<int> { co_await fg_Work(); co_return Result; }); } // C? a gap: the keeper may be another job, silent for a result by value too
TCFuture<int> b04() { auto pJob = fg_MakeJob(); int &Result = pJob->m_Result; return fg_CallSafe([&Result, pKeep = fg_OtherV(pJob)]() -> TCFuture<int> { co_await fg_Work(); co_return Result; }); } // C? a gap: the keeper may be another job, silent for a result by value too
TCFuture<int> b05() { auto pJob = fg_MakeJob(); int &Result = pJob->m_Result; fg_Swapped(pJob); return fg_CallSafe([&Result, pJob]() -> TCFuture<int> { co_await fg_Work(); co_return Result; }); } // W replaced
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: a TCFuture coroutine lambda uses 'Result', which it captures by reference, after a su{{.*}}
TCFuture<int> b06() { auto pJob = fg_MakeJob(); int &Result = pJob->m_Result; return fg_CallSafe([&Result, pJob]() -> TCFuture<int> { co_await fg_Work(); co_return Result; }); } // C
TCFuture<int> b07() { auto pJob = fg_MakeJob(); int &Result = pJob->m_Result; auto pCopy = fg_Other(pJob); return fg_CallSafe([&Result, pCopy]() -> TCFuture<int> { co_await fg_Work(); co_return Result; }); } // C? a gap: the keeper may be another job, silent for a result by value too
bool fg_Has(CJob *_p) { return fg_NextJob(_p) != nullptr; } bool fg_HasV(CJob *_p) { fg_NextJobV(_p); return _p != nullptr; }
TCFuture<bool> c01(CJob *_p) { co_await fg_Work(); co_return fg_Has(_p); } // W it can read the job
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: TCFuture coroutine 'c01' uses '_p' after a suspension, but it takes it as 'CJob *', w{{.*}}
TCFuture<bool> c02(CJob *_p) { co_await fg_Work(); co_return fg_HasV(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: TCFuture coroutine 'c02' uses '_p' after a suspension, but it takes it as 'CJob *', w{{.*}}
TCFuture<bool> c03(CJob *_p) { co_await fg_Work(); co_return fg_NextJob(_p) != nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: TCFuture coroutine 'c03' uses '_p' after a suspension, but it takes it as 'CJob *', w{{.*}}
struct CStrSpan { char const *m_pStr; unsigned m_n; }; CStrSpan &fg_RepS(CStrSpan &_s); struct CKeep { TCSharedPointer<CJob> m_p; }; TCSharedPointer<CJob> &fg_SwappedR(TCSharedPointer<CJob> &_p); extern char const *g_pC;
TCFuture<int> s1(CStrSpan _s) { char c = 0; _s = CStrSpan{&c, 1}; CStrSpan q = fg_RepS(_s); co_await fg_Work(); co_return *q.m_pStr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: TCFuture coroutine 's1' uses '_s' after a suspension, but it takes it as 'CStrSpan', {{.*}}
TCFuture<int> s2(CStrSpan _s) { char c = 0; _s = CStrSpan{&c, 1}; CStrSpan q = fg_RepS(_s); co_await fg_Work(); co_return *_s.m_pStr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: TCFuture coroutine 's2' uses '_s' after a suspension, but it takes it as 'CStrSpan', {{.*}}
