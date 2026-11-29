// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 347, thread-local finding 1: of a part that is a slot of class type
// (an iterator or a handle, which can hold data by value too) given back by
// reference or pointer, the declaration can't tell a member of the handle
// from what it points to: judged as both, every report of either reading.
// The callees have no body in any translation unit (lines marked // W must
// warn in one of the checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; };
struct CHandle
{
	CPlain m_Cache;
	CPlain *m_p;
	CPlain &operator * () const;
	DMibReturnsPart() CPlain &f_Cache();
};
struct CHolder
{
	CHandle m_Handle;
	DMibReturnsPart(m_Handle) CPlain &f_Get();
};
CPlain &fg_Cache(DMibReturnsPart() CHandle &_Handle);
thread_local CHandle t_Handle;
thread_local CHolder t_Holder;
CPlain *g_pOut;
// The object form.
void fg_Object() { g_pOut = &t_Handle.f_Cache(); } // W (not reported by e94503ca1f65)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:29: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_ObjectDirect() { g_pOut = &t_Handle.m_Cache; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:35: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
// The parameter form.
void fg_Parameter() { g_pOut = &fg_Cache(t_Handle); } // W (not reported by e94503ca1f65)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:32: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
// The member form.
void fg_Member() { g_pOut = &t_Holder.f_Get(); } // W (not reported by e94503ca1f65)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:29: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_MemberDirect() { g_pOut = &t_Holder.m_Handle.m_Cache; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:35: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
// In the coroutine check.
TCFuture<int> fg_CoObject() { CPlain *p = &t_Handle.f_Cache(); co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by e94503ca1f65)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:97: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoObjectDirect() { CPlain *p = &t_Handle.m_Cache; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:101: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoParameter() { CPlain *p = &fg_Cache(t_Handle); co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by e94503ca1f65)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:100: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoMember() { CPlain *p = &t_Holder.f_Get(); co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by e94503ca1f65)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:95: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoMemberDirect() { CPlain *p = &t_Holder.m_Handle.m_Cache; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:110: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
