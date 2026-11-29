// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-capture %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 353, static-storage finding 1: a call's result annotation is read
// through ONE use-site accessor (resultAnnotationHolds), which holds the rule
// that a call made on, or given, an object still being initialized proves
// nothing by its result annotation (round 344), for the credit as for the
// verification. Each annotated shape reports as its unannotated twin; 3fa7def7828b
// credited the annotated ones.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CDescription { int m_Id = 0; };
inline CDescription g_D;
using CTask = NMib::NFunction::TCFunction<TCFuture<int> ()>;
struct CHolderLaterCall
{
	CHolderLaterCall() : m_fTask([&r = *f_GetLater()]() -> TCFuture<int> { co_await fg_Suspend(); co_return r.m_Id; }) {} // W (not reported by 3fa7def7828b): m_pLater has no value yet
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: a TCFuture coroutine lambda uses 'r', which it captures by reference, after a suspension, when 'r' may be gone{{.*}}
	DMibStaticStorage CDescription const *f_GetLater() const { return m_pLater; }
	CTask m_fTask;
	DMibStaticStorage CDescription const *m_pLater = &g_D;
};
struct CHolderLaterCallPlain
{
	CHolderLaterCallPlain() : m_fTask([&r = *f_GetLater()]() -> TCFuture<int> { co_await fg_Suspend(); co_return r.m_Id; }) {} // W: the unannotated twin
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: a TCFuture coroutine lambda uses 'r', which it captures by reference, after a suspension, when 'r' may be gone{{.*}}
	CDescription const *f_GetLater() const { return m_pLater; }
	CTask m_fTask;
	CDescription const *m_pLater = &g_D;
};
struct CHolderEarlierCall
{
	CHolderEarlierCall() : m_fTask([&r = *f_GetEarlier()]() -> TCFuture<int> { co_await fg_Suspend(); co_return r.m_Id; }) {} // W (not reported by 3fa7def7828b): made on the object being initialized, which the callee may read anywhere
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a TCFuture coroutine lambda uses 'r', which it captures by reference, after a suspension, when 'r' may be gone{{.*}}
	DMibStaticStorage CDescription const *f_GetEarlier() const { return m_pEarlier; }
	DMibStaticStorage CDescription const *m_pEarlier = &g_D;
	CTask m_fTask;
};
// a free function given the object being made
struct CPair2;
DMibStaticStorage CDescription const *fg_Read(CPair2 const &_Pair);
struct CPair2 { CTask m_fTask; DMibStaticStorage CDescription const *m_pB = &g_D; };
DMibStaticStorage CDescription const *fg_Read(CPair2 const &_Pair) { return _Pair.m_pB; }
void fg_Pairs()
{
	CPair2 X{[&r = *fg_Read(X)]() -> TCFuture<int> { co_await fg_Suspend(); co_return r.m_Id; }}; // W (not reported by 3fa7def7828b): given the object being initialized
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: a TCFuture coroutine lambda captures 'r' by reference but is not called directly where 'r' is, so it can run a{{.*}}
	(void)X;
}
struct CPair2Plain;
CDescription const *fg_ReadPlain(CPair2Plain const &_Pair);
struct CPair2Plain { CTask m_fTask; CDescription const *m_pB = &g_D; };
void fg_PairsPlain()
{
	CPair2Plain Y{[&r = *fg_ReadPlain(Y)]() -> TCFuture<int> { co_await fg_Suspend(); co_return r.m_Id; }}; // W: the unannotated twin
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: a TCFuture coroutine lambda captures 'r' by reference but is not called directly where 'r' is, so it can run a{{.*}}
	(void)Y;
}
