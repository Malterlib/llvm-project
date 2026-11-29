// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 356, thread-local findings 1-3, declaration-only DMibReturnsPart
// callees. 1: given `*pL` or `pL[0]`, as a reference parameter or as the
// object, it designates what `pL` points to, as `pL` given to a pointer
// parameter does, also of a handle part. 2: a handle given BY VALUE, copied
// from a named local, is that local (the implicit copy looked through).
// 3: what the unannotated call reports only through the fallback for an
// unknown result (an unseen member function's reference result an unknown
// part of its object) is replaced by the declared parts: a parameter-form
// part is a part of that argument, not of the object. Lines marked // W
// must warn in one of the checks, // C must stay clean in both.
#include "malterlib-actor-phase.h"
struct CData { int m_Value; CData *m_p; };
struct CHolder { CData *m_pTarget; CData m_Own; };
struct CHandle { CData *m_pTarget; CData m_Own; CData &operator*() const; CData *operator->() const; };
struct CIterator { CData *m_pCurrent; CData &operator*() const; CData *operator->() const; CIterator &operator++(); };
CData &fg_InHolder(DMibReturnsPart() CHolder &_h);
CData *fg_InHolderP(DMibReturnsPart() CHolder *_h);
CHolder &fg_Self(DMibReturnsPart() CHolder &_h);
CData &fg_InHandle(DMibReturnsPart() CHandle &_h);
CData &fg_Deref(DMibReturnsPart() CIterator _It);
thread_local CData t_X;
thread_local CData t_Arr[4];
CData *g_p;
TCFuture<int> fg_Suspend();
TCFuture<int> fg_Star() { CHolder L{nullptr, {0, &t_X}}; CHolder *pL = &L; CData *p = fg_InHolder(*pL).m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (coroutine check: not reported by 7621b778fe18): given `*pL`
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:142: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:50: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
TCFuture<int> fg_Index() { CHolder L{nullptr, {0, &t_X}}; CHolder *pL = &L; CData *p = fg_InHolder(pL[0]).m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (coroutine check: not reported by 7621b778fe18): given `pL[0]`
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:145: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:51: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
TCFuture<int> fg_Pointer() { CHolder L{nullptr, {0, &t_X}}; CHolder *pL = &L; CData *p = fg_InHolderP(pL)->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: control: given `pL` to a pointer parameter
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:146: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
TCFuture<int> fg_Direct() { CHolder L{nullptr, {0, &t_X}}; CData *p = fg_InHolder(L).m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: control: given `L`
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:124: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:52: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
TCFuture<int> fg_Self() { CHolder L{&t_X, {}}; CHolder *pL = &L; CData *p = fg_Self(*pL).m_pTarget; co_await fg_Suspend(); co_return p->m_Value; } // W (coroutine check: not reported by 7621b778fe18): the whole given as `*pL`
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:134: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:37: warning: a pointer to thread-local data is stored in the member 'm_pTarget', which can outlive the expression and be us{{.*}}
void fg_Store() { CHolder L{nullptr, {0, &t_X}}; CHolder *pL = &L; g_p = fg_InHolder(*pL).m_p; } // W: stored, given `*pL`
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:74: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_Handle() { CHandle H{&t_X, {}}; CHandle *pH = &H; CData &r = fg_InHandle(*pH); co_await fg_Suspend(); co_return r.m_Value; } // W (coroutine check: not reported by 7621b778fe18): a handle given `*pH`
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:130: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:39: warning: a pointer to thread-local data is stored in the member 'm_pTarget', which can outlive the expression and be us{{.*}}
TCFuture<int> fg_HandleIndex() { CHandle H{&t_X, {}}; CHandle *pH = &H; CData &r = fg_InHandle(pH[0]); co_await fg_Suspend(); co_return r.m_Value; } // W (coroutine check: not reported by 7621b778fe18): a handle given `pH[0]`
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:137: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:44: warning: a pointer to thread-local data is stored in the member 'm_pTarget', which can outlive the expression and be us{{.*}}
TCFuture<int> fg_HandleDirect() { CHandle H{&t_X, {}}; CData &r = fg_InHandle(H); co_await fg_Suspend(); co_return r.m_Value; } // W: control: a handle given directly
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:116: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:45: warning: a pointer to thread-local data is stored in the member 'm_pTarget', which can outlive the expression and be us{{.*}}
void fg_ByValue() { CIterator It{&t_Arr[0]}; g_p = &fg_Deref(It); } // W: an iterator given by value from a named local, stored
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:34: warning: a pointer to thread-local data is stored in the member 'm_pCurrent', which can outlive the expression and be u{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:52: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_ByValueAwait() { CIterator It{&t_Arr[0]}; CData &r = fg_Deref(It); co_await fg_Suspend(); co_return r.m_Value; } // W (coroutine check: not reported by 7621b778fe18): the same, held across a suspension
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:118: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:48: warning: a pointer to thread-local data is stored in the member 'm_pCurrent', which can outlive the expression and be u{{.*}}
TCFuture<int> fg_ByValueTemporary() { CData &r = fg_Deref(CIterator{&t_Arr[0]}); co_await fg_Suspend(); co_return r.m_Value; } // W: control: a temporary
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:115: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:69: warning: a pointer to thread-local data is stored in the member 'm_pCurrent', which can outlive the expression and be u{{.*}}
struct COther { CData m_Data; };
struct CUnseen
{
	CData m_Data;
	CData &f_Get(DMibReturnsPart() COther &_o);
	DMibReturnsPart() CData &f_GetObject();
	DMibReturnsPart(m_Data) CData &f_GetMember();
};
thread_local CUnseen t_U;
// The parameter form names the argument, not the object: what the
// unannotated call reports only through the unknown-result fallback (an
// unseen member function's reference result taken as an unknown part of
// its object) is replaced by the declared part, which list E verifies where
// the function is defined.
void fg_ParameterForm() { COther Local; g_p = &t_U.f_Get(Local); } // C: the parameter form, a part of the local argument
void fg_ObjectForm() { g_p = &t_U.f_GetObject(); } // W: the object form, a part of the thread-local object
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:30: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
void fg_MemberForm() { g_p = &t_U.f_GetMember(); } // W: the member form, a member of the thread-local object
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:30: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
