// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// What a function whose body can't be seen gives back may be what it is given
// by a pointer, a reference or a class by value that can refer, as a body that
// gives it back would: thread-local data given to it is thread-local data
// where its result is used after a suspension or stored (lines marked // W
// must warn in one of the two checks, // C must stay clean in both). Not where
// its declaration says it gives back none of it (DMibReturnsNew,
// DMibNotGivenBack, DMibReturnsGivenThreadLocal). What it gives is still also
// what can't be told: a store through it is no store into a local.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"

TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; CPlain *m_pNext = nullptr; };
thread_local CPlain t_Plain;
CPlain g_Plain;
DMibReturnsThreadLocal CPlain &fg_Hidden();
struct CHolder { CPlain *m_pPlain = nullptr; };
CPlain *fg_IdPlain(CPlain *_p);
CPlain &fg_IdRef(CPlain &_r);
CPlain *fg_FromHolder(CHolder _Holder);
struct CHelper { CPlain *f_Id(CPlain *_p); };
inline CPlain *fg_OtherVis(CPlain *_p) { return &g_Plain; }
DMibReturnsNew CPlain *fg_IdNew(CPlain *_p);
CPlain *fg_IdNotGiven(DMibNotGivenBack CPlain *_p);
DMibReturnsGivenThreadLocal CPlain *fg_ForThread(CPlain *_p, int _ThreadID);

// Used after a suspension (the cell l03), by reference, in a holder, by a
// member function of another object, a thread_local variable.
TCFuture<int> fg_CoByValue()
{
	CPlain *p = fg_IdPlain(&fg_Hidden());
	co_await fg_Suspend();
	co_return p->m_Value; // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:12: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
}
TCFuture<int> fg_CoByReference()
{
	CPlain &r = fg_IdRef(fg_Hidden());
	co_await fg_Suspend();
	co_return r.m_Value; // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:12: warning: 'r' refers to thread-local data of the thread that ran before the suspension{{.*}}
}
TCFuture<int> fg_CoHolder()
{
	CPlain *p = fg_FromHolder(CHolder{&fg_Hidden()});
	co_await fg_Suspend();
	co_return p->m_Value; // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:12: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
}
TCFuture<int> fg_CoMember()
{
	CHelper Helper;
	CPlain *p = Helper.f_Id(&t_Plain);
	co_await fg_Suspend();
	co_return p->m_Value; // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:12: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
}
// Stored (the cell l10), also from a local.
void fg_StByValue(CHolder &_Holder)
{
	_Holder.m_pPlain = fg_IdPlain(&fg_Hidden()); // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:21: warning: a pointer to thread-local data is stored in the member 'm_pPlain'{{.*}}
}
void fg_StFromLocal(CHolder &_Holder)
{
	CPlain *p = &t_Plain;
	_Holder.m_pPlain = fg_IdPlain(p); // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:21: warning: a pointer to thread-local data is stored in the member 'm_pPlain'{{.*}}
}
// A store through what it gives is a store where it can't be told, as before.
void fg_StThrough()
{
	CPlain Local;
	fg_IdPlain(&Local)->m_pNext = &t_Plain; // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:32: warning: a pointer to thread-local data is stored in the member 'm_pNext'{{.*}}
	fg_IdPlain(&t_Plain)->m_pNext = &t_Plain; // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:34: warning: a pointer to thread-local data is stored in the member 'm_pNext'{{.*}}
}

// A body that can be seen to give something else; declared to give a new
// object, not that argument, the data of the thread it names; got again
// after the suspension.
TCFuture<int> fg_CoOther()
{
	CPlain *p = fg_OtherVis(&fg_Hidden());
	CPlain *q = fg_IdNew(&fg_Hidden());
	CPlain *r = fg_IdNotGiven(&fg_Hidden());
	CPlain *s = fg_ForThread(&fg_Hidden(), 1);
	co_await fg_Suspend();
	CPlain *t = fg_IdPlain(&fg_Hidden());
	co_return p->m_Value + q->m_Value + r->m_Value + s->m_Value + t->m_Value; // C
}
void fg_StOther(CHolder &_Holder)
{
	_Holder.m_pPlain = fg_OtherVis(&fg_Hidden()); // C
	_Holder.m_pPlain = fg_IdNew(&fg_Hidden()); // C
	_Holder.m_pPlain = fg_IdNotGiven(&fg_Hidden()); // C
	_Holder.m_pPlain = fg_IdPlain(&g_Plain); // C
}
