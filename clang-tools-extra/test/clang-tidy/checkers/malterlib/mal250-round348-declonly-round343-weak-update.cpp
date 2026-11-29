// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 348: the declaration-only variant of mal250-round343-weak-update.cpp (every body of a
// function declared DMibReturnsPart removed), pinned: the annotation alone
// supplies the answer there.
// Round 343, thread-local finding 1: a write at an unknown position inside an
// object (through a DMibReturnsPart result) is a weak update: it only adds a
// possible value to every slot it could have hit, found through arrays by
// the element type, by-value members and bases, and never replaces or covers
// what is known of a slot (lines marked // W must warn in one of the two
// checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; };
thread_local CPlain t_X;
CPlain g_Shared;
CPlain *g_p;
struct CArr
{
	CPlain *m_p;
	CPlain *m_a[2];
	DMibReturnsPart(m_a) CPlain *&f_SlotMember() ;
	DMibReturnsPart() CPlain *&f_SlotObject() ;
	CPlain *&f_SlotPlain() { return m_a[0]; }
};
inline CArr *fg_PartBody(DMibReturnsPart() CArr *_p) ;
inline CArr *fg_Body(CArr *_p) { return _p; }
CArr *fg_PartDeclared(DMibReturnsPart() CArr *_p);
CArr *fg_Declared(CArr *_p);
// The member and the object form.
TCFuture<int> fg_Member() { CArr Local{}; Local.f_SlotMember() = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:131: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:66: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
TCFuture<int> fg_Object() { CArr Local{}; Local.f_SlotObject() = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:131: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:66: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
TCFuture<int> fg_Plain() { CArr Local{}; Local.f_SlotPlain() = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:129: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:64: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
TCFuture<int> fg_Direct() { CArr Local{}; Local.m_a[0] = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:123: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:58: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
// The free-function form with a body.
TCFuture<int> fg_FreeBody() { CArr Local{}; fg_PartBody(&Local)->m_a[0] = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:140: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:75: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
TCFuture<int> fg_FreeBodyPlain() { CArr Local{}; fg_Body(&Local)->m_a[0] = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:141: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:76: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
void fg_StoreBody() { CArr Local{}; fg_PartBody(&Local)->m_a[0] = &t_X; g_p = Local.m_a[0]; } // W (not reported by cc714de033be)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:67: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:79: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expr{{.*}}
void fg_StoreBodyPlain() { CArr Local{}; fg_Body(&Local)->m_a[0] = &t_X; g_p = Local.m_a[0]; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:68: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:80: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expr{{.*}}
void fg_StoreDirect() { CArr Local{}; Local.m_a[0] = &t_X; g_p = Local.m_a[0]; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:54: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:66: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expr{{.*}}
// Without a body: of the slot the part gives, what it is assigned may be in
// any slot of fitting type, also an element of an array; the unannotated
// twin gives the local to what can't be seen, which tells nothing.
CPlain *&fg_SlotPartDeclared(DMibReturnsPart() CArr &_o);
CPlain *&fg_SlotDeclared(CArr &_o);
TCFuture<int> fg_SlotDeclaredPart() { CArr Local{}; fg_SlotPartDeclared(Local) = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:147: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:82: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
TCFuture<int> fg_SlotDeclaredPlain() { CArr Local{}; fg_SlotDeclared(Local) = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // C
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:79: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
TCFuture<int> fg_FreeDeclared() { CArr Local{}; fg_PartDeclared(&Local)->m_a[0] = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:148: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:83: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
TCFuture<int> fg_FreeDeclaredPlain() { CArr Local{}; fg_Declared(&Local)->m_a[0] = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // C
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:84: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
// A record written through a part into an array of records.
struct CHolder { CPlain *m_p; CPlain *m_q; int m_i; };
struct COuter { CHolder m_a[2]; };
CHolder &fg_ElementPart(DMibReturnsPart() COuter &_o);
inline CHolder &fg_ElementPartBody(DMibReturnsPart() COuter &_o) ;
inline CHolder &fg_ElementBody(COuter &_o) { return _o.m_a[1]; }
TCFuture<int> fg_RecordPart() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_ElementPart(Local) = Other; CPlain *p = Local.m_a[0].m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:176: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:63: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
TCFuture<int> fg_RecordPartBody() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_ElementPartBody(Local) = Other; CPlain *p = Local.m_a[1].m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:184: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:67: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
TCFuture<int> fg_RecordBody() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_ElementBody(Local) = Other; CPlain *p = Local.m_a[1].m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:176: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:63: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
TCFuture<int> fg_RecordDirect() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; Local.m_a[1] = Other; CPlain *p = Local.m_a[1].m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:169: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:65: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// A precise earlier write survives an unknown-position write of another value.
TCFuture<int> fg_SurvivesSlot() { CArr Local{}; Local.m_a[0] = &t_X; fg_SlotPartDeclared(Local) = &g_Shared; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:169: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:64: warning: a pointer to thread-local data is stored in what the expression refers to, which can outli{{.*}}
TCFuture<int> fg_SurvivesMember() { CArr Local{}; Local.m_p = &t_X; fg_SlotPartDeclared(Local) = &g_Shared; CPlain *p = Local.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:165: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:63: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
TCFuture<int> fg_Survives() { CArr Local{}; Local.m_p = &t_X; fg_PartBody(&Local)->m_a[1] = &g_Shared; CPlain *p = Local.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:160: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:57: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
