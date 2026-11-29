// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 339, thread-local finding 1: DMibReturnsPart says the result is SOME
// part of the argument, not which: a member read through it stands for the
// argument's object with an unknown path inside it, read as anything stored
// anywhere in that object (lines marked // W must warn in one of the two
// checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_x; };
struct CInner { CPlain *m_p; };
struct COuter
{
	CPlain *m_p;
	CInner m_Inner;
	DMibReturnsPart(m_Inner) CInner &f_Inner() { return m_Inner; }
	DMibReturnsPart() CInner &f_InnerObject() { return m_Inner; }
	CInner &f_InnerPlain() { return m_Inner; }
};
CInner *fg_Inner(DMibReturnsPart() COuter *_p) { return &_p->m_Inner; }
CInner *fg_InnerDeclared(DMibReturnsPart() COuter *_p);
CInner *fg_InnerPlain(COuter *_p) { return &_p->m_Inner; }
CInner &fg_InnerReference(DMibReturnsPart() COuter &_Outer) { return _Outer.m_Inner; }
COuter *fg_Same(DMibReturnsPart() COuter *_p) { return _p; }
thread_local CPlain t_P;
CPlain *g_p;
// The member form.
TCFuture<int> fg_Member() { COuter Local{nullptr, {&t_P}}; CPlain *p = Local.f_Inner().m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 0303f031ecec)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:52: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:126: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_MemberObject() { COuter Local{nullptr, {&t_P}}; CPlain *p = Local.f_InnerObject().m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 0303f031ecec)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:58: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:138: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_MemberPlain() { COuter Local{nullptr, {&t_P}}; CPlain *p = Local.f_InnerPlain().m_p; co_await fg_Suspend(); co_return p->m_x; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:57: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:136: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_MemberWritten() { COuter Local{nullptr, {&t_P}}; CPlain *p = Local.m_Inner.m_p; co_await fg_Suspend(); co_return p->m_x; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:59: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:131: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
void fg_StoreMember() { COuter Local{nullptr, {&t_P}}; g_p = Local.f_Inner().m_p; } // W (not reported by 0303f031ecec)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:48: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:62: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expr{{.*}}
void fg_StoreMemberPlain() { COuter Local{nullptr, {&t_P}}; g_p = Local.f_InnerPlain().m_p; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:67: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expr{{.*}}
// The free-function form.
TCFuture<int> fg_Free() { COuter Local{nullptr, {&t_P}}; CPlain *p = fg_Inner(&Local)->m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 0303f031ecec)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:126: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_FreeDeclared() { COuter Local{nullptr, {&t_P}}; CPlain *p = fg_InnerDeclared(&Local)->m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 0303f031ecec)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:58: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:142: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_FreeReference() { COuter Local{nullptr, {&t_P}}; CPlain *p = fg_InnerReference(Local).m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 0303f031ecec)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:59: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:142: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_FreePlain() { COuter Local{nullptr, {&t_P}}; CPlain *p = fg_InnerPlain(&Local)->m_p; co_await fg_Suspend(); co_return p->m_x; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:55: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:136: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_FreeElsewhere() { COuter Local{&t_P, {nullptr}}; CPlain *p = fg_Inner(&Local)->m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 0303f031ecec) anything stored anywhere in the object
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:49: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:135: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// The whole-object part, as before.
TCFuture<int> fg_Whole() { COuter Local{&t_P, {nullptr}}; CPlain *p = fg_Same(&Local)->m_p; co_await fg_Suspend(); co_return p->m_x; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:126: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// The store through the part: NOT reported, the stated gap of round 339 (a
// write through it isn't yet seen by a read of the member it may be).
TCFuture<int> fg_StoreThrough() { COuter Local{nullptr, {nullptr}}; fg_Inner(&Local)->m_p = &t_P; CPlain *p = Local.m_Inner.m_p; co_await fg_Suspend(); co_return p->m_x; }
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:93: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
TCFuture<int> fg_StoreThroughWritten() { COuter Local{nullptr, {nullptr}}; Local.m_Inner.m_p = &t_P; CPlain *p = Local.m_Inner.m_p; co_await fg_Suspend(); co_return p->m_x; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:96: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:166: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
