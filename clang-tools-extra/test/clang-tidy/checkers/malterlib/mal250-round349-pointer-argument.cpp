// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 349, thread-local finding 2: the object a pointer argument of a
// declaration-only DMibReturnsPart call points to is found through the flow
// (a pointer local set to `&Local`, the object form through a pointer, a
// handle), the designation the access written on the argument (`pH->m_Ref`)
// uses, not only when the argument is written `&Local`; where the flow can't
// tell either, the call is judged as before this work (lines marked // W
// must warn in one of the two checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; };
thread_local CPlain t_X;
CPlain *g_p;
struct CRef { CPlain *m_p; };
struct CHolder2
{
	CRef m_Ref;
	DMibReturnsPart() CRef f_CopyRef() const;
};
CRef fg_CopyRef(DMibReturnsPart() CHolder2 const *_p);
struct CH { CPlain *m_p; CPlain &operator*() const; };
CPlain &fg_Deref(DMibReturnsPart() CH const *_pH);
// A local copy of the part.
TCFuture<int> fg_CoLocal() { CHolder2 Local{CRef{&t_X}}; CHolder2 *pH = &Local; CRef r = fg_CopyRef(pH); CPlain *p = r.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:158: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:50: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
void fg_StLocal() { CHolder2 Local{CRef{&t_X}}; CHolder2 *pH = &Local; CRef r = fg_CopyRef(pH); g_p = r.m_p; } // W (the store into g_p not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:103: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoLocalAddress() { CHolder2 Local{CRef{&t_X}}; CRef r = fg_CopyRef(&Local); CPlain *p = r.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:146: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:57: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// The object form through a pointer.
TCFuture<int> fg_CoObject() { CHolder2 Local{CRef{&t_X}}; CHolder2 *pH = &Local; CPlain *p = pH->f_CopyRef().m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:148: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:51: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
void fg_StObject() { CHolder2 Local{CRef{&t_X}}; CHolder2 *pH = &Local; CRef r = pH->f_CopyRef(); g_p = r.m_p; } // W (the store into g_p not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:105: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
// Inline.
TCFuture<int> fg_CoInline() { CHolder2 Local{CRef{&t_X}}; CHolder2 *pH = &Local; CPlain *p = fg_CopyRef(pH).m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:147: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:51: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
void fg_StInline() { CHolder2 Local{CRef{&t_X}}; CHolder2 *pH = &Local; g_p = fg_CopyRef(pH).m_p; } // W (the store into g_p not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:79: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoDirect() { CHolder2 Local{CRef{&t_X}}; CHolder2 *pH = &Local; CPlain *p = pH->m_Ref.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W the access written on the argument
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:142: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:51: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// A handle.
TCFuture<int> fg_CoHandle() { CH Local{&t_X}; CH *pH = &Local; CPlain *p = &fg_Deref(pH); co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:124: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:40: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
void fg_StHandle() { CH Local{&t_X}; CH *pH = &Local; g_p = &fg_Deref(pH); } // W (the store into g_p not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:31: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:61: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoHandleAddress() { CH Local{&t_X}; CPlain *p = &fg_Deref(&Local); co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:118: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:47: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// What the flow can't tell, the access written on it neither.
TCFuture<int> fg_CoParameter(CHolder2 *pH) { pH->m_Ref.m_p = &t_X; CRef r = fg_CopyRef(pH); CPlain *p = r.m_p; co_await fg_Suspend(); co_return p->m_Value; } // C as fg_CoParameterDirect
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:62: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
TCFuture<int> fg_CoParameterDirect(CHolder2 *pH) { pH->m_Ref.m_p = &t_X; CRef r = pH->m_Ref; CPlain *p = r.m_p; co_await fg_Suspend(); co_return p->m_Value; } // C
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:68: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
