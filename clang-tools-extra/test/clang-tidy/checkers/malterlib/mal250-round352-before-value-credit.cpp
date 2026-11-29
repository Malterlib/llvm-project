// RUN: %check_clang_tidy -check-suffix=CAPTURE -std=c++23-or-later %s malterlib-coroutine-reference-capture %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 352, static-storage finding 1: the "before it has its value" rule
// is part of the use-site accessors (staticStorageAt, entriesOfAt,
// setInConstructorAt): an annotated declaration read before it has its
// value is credited nowhere, judged as the same declaration unannotated, in
// the credit and the verification alike; each shape is next to its
// unannotated twin, which gets the same report (lines marked // W must warn
// in the check, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CDescription { int m_Id = 0; };
inline CDescription g_D;
using CTask = NMib::NFunction::TCFunction<TCFuture<int> ()>;
struct CHolderLater
{
	CHolderLater() : m_fTask([&r = *m_pLater]() -> TCFuture<int> { co_await fg_Suspend(); co_return r.m_Id; }) {} // W (not reported by d30e1c652e01): m_pLater has no value yet
// CHECK-MESSAGES-CAPTURE: :[[@LINE-1]]:29: warning: a TCFuture coroutine lambda uses 'r', which it captures by reference, after a suspension, when 'r' may be gone{{.*}}
	CTask m_fTask;
	DMibStaticStorage CDescription const *m_pLater = &g_D;
};
struct CHolderLaterPlain
{
	CHolderLaterPlain() : m_fTask([&r = *m_pLater]() -> TCFuture<int> { co_await fg_Suspend(); co_return r.m_Id; }) {} // W the unannotated twin
// CHECK-MESSAGES-CAPTURE: :[[@LINE-1]]:34: warning: a TCFuture coroutine lambda uses 'r', which it captures by reference, after a suspension, when 'r' may be gone{{.*}}
	CTask m_fTask;
	CDescription const *m_pLater = &g_D;
};
struct CHolderEarlier
{
	CHolderEarlier() : m_fTask([&r = *m_pEarlier]() -> TCFuture<int> { co_await fg_Suspend(); co_return r.m_Id; }) {} // C it has its value
	DMibStaticStorage CDescription const *m_pEarlier = &g_D;
	CTask m_fTask;
};
CTask g_fTask;
CTask g_fTaskPlain;
DMibStaticStorage inline CDescription const *g_pOwn = (g_fTask = [&r = *g_pOwn]() -> TCFuture<int> { co_await fg_Suspend(); co_return r.m_Id; }, &g_D); // W (not reported by d30e1c652e01): read in its own initializer
// CHECK-MESSAGES-CAPTURE: :[[@LINE-1]]:68: warning: a TCFuture coroutine lambda captures 'r' by reference but is not called directly where 'r' is, so it can run a{{.*}}
inline CDescription const *g_pOwnPlain = (g_fTaskPlain = [&r = *g_pOwnPlain]() -> TCFuture<int> { co_await fg_Suspend(); co_return r.m_Id; }, &g_D); // W the unannotated twin
// CHECK-MESSAGES-CAPTURE: :[[@LINE-1]]:60: warning: a TCFuture coroutine lambda captures 'r' by reference but is not called directly where 'r' is, so it can run a{{.*}}
struct CPair { CTask m_fTask; DMibStaticStorage CDescription const *m_pB = &g_D; };
struct CPairPlain { CTask m_fTask; CDescription const *m_pB = &g_D; };
void fg_Pairs()
{
	CPair X{[&r = *X.m_pB]() -> TCFuture<int> { co_await fg_Suspend(); co_return r.m_Id; }}; // W (not reported by d30e1c652e01): through the object being made
// CHECK-MESSAGES-CAPTURE: :[[@LINE-1]]:12: warning: a TCFuture coroutine lambda captures 'r' by reference but is not called directly where 'r' is, so it can run a{{.*}}
	CPairPlain Y{[&r = *Y.m_pB]() -> TCFuture<int> { co_await fg_Suspend(); co_return r.m_Id; }}; // W the unannotated twin
// CHECK-MESSAGES-CAPTURE: :[[@LINE-1]]:17: warning: a TCFuture coroutine lambda captures 'r' by reference but is not called directly where 'r' is, so it can run a{{.*}}
	(void)X;
	(void)Y;
}
