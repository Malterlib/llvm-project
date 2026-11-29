// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 353, thread-local finding 1 (a regression of round 352): "can't
// tell" has a direction. To recognise data whose misuse is reported (a
// listed or body-getter function called through a local pointer, also one
// the shared tracked-local routine doesn't track, captured by reference),
// the answer is never weaker than before this work: where the routine can't
// tell, the older answer (what the unchanged local is made with), one-sided;
// as a proof it establishes nothing. Every report here is what the pre-work
// build (round 276) gives (lines marked // W must warn in one of the checks,
// // C must stay clean in all).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; CPlain *m_pNext; };
thread_local CPlain t_X;
CPlain *g_p;
CPlain &fg_ConcurrencyThreadLocal();
CPlain &fg_Getter() { static thread_local CPlain s_Value; return s_Value; }
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:66: warning: a reference to thread-local data is returned as a type that isn't a reference to a thread-local type, so what {{.*}}
using FGet = CPlain &(*)();
void fg_Look(FGet const *);
void fg_LookRef(FGet const &);
TCFuture<int> fg_A() { FGet f = &fg_ConcurrencyThreadLocal; CPlain &r = f(); co_await fg_Suspend(); co_return r.m_Value; } // W: control
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:111: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
TCFuture<int> fg_B() { FGet f = &fg_ConcurrencyThreadLocal; fg_Look(&f); CPlain &r = f(); co_await fg_Suspend(); co_return r.m_Value; } // C: address given to what can't be seen: as round 276
TCFuture<int> fg_C() { FGet f = &fg_ConcurrencyThreadLocal; auto g = [&] { return f; }; fg_Look(nullptr); CPlain &r = f(); co_await fg_Suspend(); co_return r.m_Value + (g() != nullptr); } // W (not reported by 3fa7def7828b): captured by reference
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:157: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
TCFuture<int> fg_D() { FGet f = &fg_ConcurrencyThreadLocal; fg_LookRef(f); CPlain &r = f(); co_await fg_Suspend(); co_return r.m_Value; } // W: given by reference to const
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:126: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_G() { FGet f = &fg_ConcurrencyThreadLocal; fg_Look(&f); g_p = &f(); } // C: address given: as round 276
void fg_H() { FGet f = &fg_ConcurrencyThreadLocal; g_p = &f(); } // W: control
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:58: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
void fg_I() { FGet f = &fg_ConcurrencyThreadLocal; auto g = [&] { return f; }; g_p = &f(); (void)g; } // W (not reported by 3fa7def7828b): captured by reference
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:86: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_J() { FGet f = &fg_ConcurrencyThreadLocal; FGet const &rf = f; CPlain &r = rf(); co_await fg_Suspend(); co_return r.m_Value; } // W: a reference to const of it
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:132: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
TCFuture<int> fg_K() { FGet f = &fg_ConcurrencyThreadLocal; FGet g = f; CPlain &r = g(); co_await fg_Suspend(); co_return r.m_Value; } // W: a copy
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:123: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
TCFuture<int> fg_L() { FGet f = &fg_ConcurrencyThreadLocal; CPlain &r = (*f)(); co_await fg_Suspend(); co_return r.m_Value; } // W: dereferenced
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:114: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
TCFuture<int> fg_M() { FGet f = &fg_ConcurrencyThreadLocal; co_await fg_Suspend(); CPlain &r = f(); co_await fg_Suspend(); co_return r.m_Value; } // W: after a suspension
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:134: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
TCFuture<int> fg_GetterDirect() { FGet fGet = &fg_Getter; CPlain &r = fGet(); co_await fg_Suspend(); co_return r.m_Value; } // W: a body getter
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:112: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
TCFuture<int> fg_GetterCaptured() { FGet fGet = &fg_Getter; auto fLater = [&] { return fGet().m_Value; }; CPlain &r = fGet(); co_await fg_Suspend(); co_return r.m_Value + fLater(); } // W (not reported by 3fa7def7828b): captured by reference
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:160: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_GetterStoreCaptured() { FGet fGet = &fg_Getter; auto fLater = [&] { return fGet().m_Value; }; g_p = &fGet(); (void)fLater; } // W (not reported by 3fa7def7828b)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:109: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
struct CEntry { int m_Value = 0; };
struct CApp : CActor
{
	static CEntry &fs_Get(CApp &_This) { return _This.mp_Entry; }
	using FGetEntry = CEntry &(*)(CApp &);
	TCFuture<int> f_Direct() { FGetEntry fGet = &fs_Get; CEntry &r = fGet(*this); co_await fg_Suspend(); co_return r.m_Value; } // W: data of the actor
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:113: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	TCFuture<int> f_Captured() { FGetEntry fGet = &fs_Get; auto fLater = [&] { return fGet(*this).m_Value; }; CEntry &r = fGet(*this); co_await fg_Suspend(); co_return r.m_Value + fLater(); } // W: captured by reference
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:166: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	CEntry mp_Entry;
};
