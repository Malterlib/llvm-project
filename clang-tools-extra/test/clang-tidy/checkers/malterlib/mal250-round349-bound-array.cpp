// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 349, thread-local finding 1: in the declaration-only path a binding
// (a reference, a pointer, a structured binding) to a part at a place that
// can't be told never designates the whole object: a write through it is a
// weak update whatever the object is, a record (mal250-round348-bound-part,
// mal250-round343-weak-update), an ARRAY of pointers or a SCALAR slot. Each
// shape is followed by its unannotated declaration-only twin (Plain), of
// which the annotated form reports at least as much (lines marked // W must
// warn in one of the two checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; };
thread_local CPlain t_X;
CPlain g_Other;
CPlain *g_p;
using CArr2 = CPlain *[2];
struct CTwoArr { CArr2 m_a; };
CPlain *&fg_ElemOf(DMibReturnsPart() CArr2 &_a);
CPlain *&fg_ElemPlain(CArr2 &_a);
CArr2 &fg_ArrOf(DMibReturnsPart() CTwoArr &_o);
CArr2 &fg_ArrPlain(CTwoArr &_o);
CPlain *&fg_SlotOf(DMibReturnsPart() CPlain *&_p);
CPlain *&fg_SlotPlain(CPlain *&_p);
TCFuture<int> fg_CoArrRefRead() { CPlain *a[2] = {&t_X, &t_X}; CPlain *&r = fg_ElemOf(a); CPlain *p = r; co_await fg_Suspend(); co_return p->m_Value; } // W: a read through a reference
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:139: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrRefRead() { CPlain *a[2] = {&t_X, &t_X}; CPlain *&r = fg_ElemOf(a); CPlain *p = r; g_p = p; } // W: a read through a reference
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:103: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrRefReadPlain() { CPlain *a[2] = {&t_X, &t_X}; CPlain *&r = fg_ElemPlain(a); CPlain *p = r; co_await fg_Suspend(); co_return p->m_Value; } // W (an unseen callee may give back what it is given): a read through a reference
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:147: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrRefReadPlain() { CPlain *a[2] = {&t_X, &t_X}; CPlain *&r = fg_ElemPlain(a); CPlain *p = r; g_p = p; } // W (an unseen callee may give back what it is given): a read through a reference
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:111: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrPtrRead() { CPlain *a[2] = {&t_X, &t_X}; CPlain **pr = &fg_ElemOf(a); CPlain *p = *pr; co_await fg_Suspend(); co_return p->m_Value; } // W: a read through a pointer
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:143: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrPtrRead() { CPlain *a[2] = {&t_X, &t_X}; CPlain **pr = &fg_ElemOf(a); CPlain *p = *pr; g_p = p; } // W: a read through a pointer
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:107: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrPtrReadPlain() { CPlain *a[2] = {&t_X, &t_X}; CPlain **pr = &fg_ElemPlain(a); CPlain *p = *pr; co_await fg_Suspend(); co_return p->m_Value; } // W (an unseen callee may give back what it is given): a read through a pointer
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:151: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrPtrReadPlain() { CPlain *a[2] = {&t_X, &t_X}; CPlain **pr = &fg_ElemPlain(a); CPlain *p = *pr; g_p = p; } // W (an unseen callee may give back what it is given): a read through a pointer
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:115: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrInlineRead() { CPlain *a[2] = {&t_X, &t_X}; CPlain *p = fg_ElemOf(a); co_await fg_Suspend(); co_return p->m_Value; } // W: the inline read
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:126: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrInlineRead() { CPlain *a[2] = {&t_X, &t_X}; CPlain *p = fg_ElemOf(a); g_p = p; } // W: the inline read
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:90: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrInlineReadPlain() { CPlain *a[2] = {&t_X, &t_X}; CPlain *p = fg_ElemPlain(a); co_await fg_Suspend(); co_return p->m_Value; } // W (an unseen callee may give back what it is given): the inline read
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:134: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrInlineReadPlain() { CPlain *a[2] = {&t_X, &t_X}; CPlain *p = fg_ElemPlain(a); g_p = p; } // W (an unseen callee may give back what it is given): the inline read
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:98: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrRefWrite() { CPlain *a[2] = {&t_X, nullptr}; CPlain *&r = fg_ElemOf(a); r = &g_Other; CPlain *p = a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 7a287ed2a9e1): a weak update through a reference
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:160: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrRefWrite() { CPlain *a[2] = {&t_X, nullptr}; CPlain *&r = fg_ElemOf(a); r = &g_Other; CPlain *p = a[0]; g_p = p; } // W: a weak update through a reference
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:124: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrRefWritePlain() { CPlain *a[2] = {&t_X, nullptr}; CPlain *&r = fg_ElemPlain(a); r = &g_Other; CPlain *p = a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W: a weak update through a reference
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:168: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrRefWritePlain() { CPlain *a[2] = {&t_X, nullptr}; CPlain *&r = fg_ElemPlain(a); r = &g_Other; CPlain *p = a[0]; g_p = p; } // W: a weak update through a reference
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:132: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrPtrWrite() { CPlain *a[2] = {&t_X, nullptr}; CPlain **pr = &fg_ElemOf(a); *pr = &g_Other; CPlain *p = a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W: a weak update through a pointer
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:164: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrPtrWrite() { CPlain *a[2] = {&t_X, nullptr}; CPlain **pr = &fg_ElemOf(a); *pr = &g_Other; CPlain *p = a[0]; g_p = p; } // W: a weak update through a pointer
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:128: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrPtrWritePlain() { CPlain *a[2] = {&t_X, nullptr}; CPlain **pr = &fg_ElemPlain(a); *pr = &g_Other; CPlain *p = a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W: a weak update through a pointer
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:172: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrPtrWritePlain() { CPlain *a[2] = {&t_X, nullptr}; CPlain **pr = &fg_ElemPlain(a); *pr = &g_Other; CPlain *p = a[0]; g_p = p; } // W: a weak update through a pointer
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:136: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrInlineWrite() { CPlain *a[2] = {&t_X, nullptr}; fg_ElemOf(a) = &g_Other; CPlain *p = a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W: the inline weak update
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:147: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrInlineWrite() { CPlain *a[2] = {&t_X, nullptr}; fg_ElemOf(a) = &g_Other; CPlain *p = a[0]; g_p = p; } // W: the inline weak update
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:111: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrInlineWritePlain() { CPlain *a[2] = {&t_X, nullptr}; fg_ElemPlain(a) = &g_Other; CPlain *p = a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W: the inline weak update
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:155: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrInlineWritePlain() { CPlain *a[2] = {&t_X, nullptr}; fg_ElemPlain(a) = &g_Other; CPlain *p = a[0]; g_p = p; } // W: the inline weak update
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:119: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrRefAdds() { CPlain *a[2] = {nullptr, nullptr}; CPlain *&r = fg_ElemOf(a); r = &t_X; CPlain *p = a[1]; co_await fg_Suspend(); co_return p->m_Value; } // W: what a write through a reference adds
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:158: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrRefAdds() { CPlain *a[2] = {nullptr, nullptr}; CPlain *&r = fg_ElemOf(a); r = &t_X; CPlain *p = a[1]; g_p = p; } // W: what a write through a reference adds
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:122: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrRefAddsPlain() { CPlain *a[2] = {nullptr, nullptr}; CPlain *&r = fg_ElemPlain(a); r = &t_X; CPlain *p = a[1]; co_await fg_Suspend(); co_return p->m_Value; } // W: what a write through a reference adds
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:109: warning: a pointer to thread-local data is stored in the variable 'r', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:166: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrRefAddsPlain() { CPlain *a[2] = {nullptr, nullptr}; CPlain *&r = fg_ElemPlain(a); r = &t_X; CPlain *p = a[1]; g_p = p; } // W: what a write through a reference adds
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:100: warning: a pointer to thread-local data is stored in the variable 'r', which can outlive the expression and be used on {{.*}}
TCFuture<int> fg_CoArrBinding() { CTwoArr o{{&t_X, nullptr}}; auto &[x, y] = fg_ArrOf(o); y = &g_Other; CPlain *p = o.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W: a weak update through a structured binding
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:160: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:46: warning: a pointer to thread-local data is stored in the member 'm_a', which can outlive the expression and be used on {{.*}}
void fg_StArrBinding() { CTwoArr o{{&t_X, nullptr}}; auto &[x, y] = fg_ArrOf(o); y = &g_Other; CPlain *p = o.m_a[0]; g_p = p; } // W: a weak update through a structured binding
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:37: warning: a pointer to thread-local data is stored in the member 'm_a', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:124: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrBindingPlain() { CTwoArr o{{&t_X, nullptr}}; auto &[x, y] = fg_ArrPlain(o); y = &g_Other; CPlain *p = o.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W: a weak update through a structured binding
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:168: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:51: warning: a pointer to thread-local data is stored in the member 'm_a', which can outlive the expression and be used on {{.*}}
void fg_StArrBindingPlain() { CTwoArr o{{&t_X, nullptr}}; auto &[x, y] = fg_ArrPlain(o); y = &g_Other; CPlain *p = o.m_a[0]; g_p = p; } // W: a weak update through a structured binding
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the member 'm_a', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:132: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoScalarRefWrite() { CPlain *s = &t_X; CPlain *&r = fg_SlotOf(s); r = &g_Other; CPlain *p = s; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 7a287ed2a9e1): a scalar slot: a weak update through a reference
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:146: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StScalarRefWrite() { CPlain *s = &t_X; CPlain *&r = fg_SlotOf(s); r = &g_Other; CPlain *p = s; g_p = p; } // W: a scalar slot: a weak update through a reference
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:110: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoScalarRefWritePlain() { CPlain *s = &t_X; CPlain *&r = fg_SlotPlain(s); r = &g_Other; CPlain *p = s; co_await fg_Suspend(); co_return p->m_Value; } // W: a scalar slot: a weak update through a reference
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:154: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StScalarRefWritePlain() { CPlain *s = &t_X; CPlain *&r = fg_SlotPlain(s); r = &g_Other; CPlain *p = s; g_p = p; } // W: a scalar slot: a weak update through a reference
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:118: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoScalarRefRead() { CPlain *s = &t_X; CPlain *&r = fg_SlotOf(s); CPlain *p = r; co_await fg_Suspend(); co_return p->m_Value; } // W: a scalar slot read through a reference
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:131: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StScalarRefRead() { CPlain *s = &t_X; CPlain *&r = fg_SlotOf(s); CPlain *p = r; g_p = p; } // W: a scalar slot read through a reference
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:95: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoScalarRefReadPlain() { CPlain *s = &t_X; CPlain *&r = fg_SlotPlain(s); CPlain *p = r; co_await fg_Suspend(); co_return p->m_Value; } // W: a scalar slot read through a reference (an unseen callee may give back what it is given)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:139: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get{{.*}}
void fg_StScalarRefReadPlain() { CPlain *s = &t_X; CPlain *&r = fg_SlotPlain(s); CPlain *p = r; g_p = p; } // W: a scalar slot read through a reference (an unseen callee may give back what it is given)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:103: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another threa{{.*}}
TCFuture<int> fg_CoScalarPtrWrite() { CPlain *s = &t_X; CPlain **pr = &fg_SlotOf(s); *pr = &g_Other; CPlain *p = s; co_await fg_Suspend(); co_return p->m_Value; } // W: a scalar slot: a weak update through a pointer
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:150: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StScalarPtrWrite() { CPlain *s = &t_X; CPlain **pr = &fg_SlotOf(s); *pr = &g_Other; CPlain *p = s; g_p = p; } // W: a scalar slot: a weak update through a pointer
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:114: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoScalarPtrWritePlain() { CPlain *s = &t_X; CPlain **pr = &fg_SlotPlain(s); *pr = &g_Other; CPlain *p = s; co_await fg_Suspend(); co_return p->m_Value; } // W: a scalar slot: a weak update through a pointer
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:158: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StScalarPtrWritePlain() { CPlain *s = &t_X; CPlain **pr = &fg_SlotPlain(s); *pr = &g_Other; CPlain *p = s; g_p = p; } // W: a scalar slot: a weak update through a pointer
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:122: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoScalarInlineWrite() { CPlain *s = &t_X; fg_SlotOf(s) = &g_Other; CPlain *p = s; co_await fg_Suspend(); co_return p->m_Value; } // W: a scalar slot: the inline weak update
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:133: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StScalarInlineWrite() { CPlain *s = &t_X; fg_SlotOf(s) = &g_Other; CPlain *p = s; g_p = p; } // W: a scalar slot: the inline weak update
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:97: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoScalarInlineWritePlain() { CPlain *s = &t_X; fg_SlotPlain(s) = &g_Other; CPlain *p = s; co_await fg_Suspend(); co_return p->m_Value; } // W: a scalar slot: the inline weak update
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:141: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StScalarInlineWritePlain() { CPlain *s = &t_X; fg_SlotPlain(s) = &g_Other; CPlain *p = s; g_p = p; } // W: a scalar slot: the inline weak update
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:105: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
