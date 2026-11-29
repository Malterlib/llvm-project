// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 348: the declaration-only variant of mal250-round340-part-records.cpp (every body of a
// function declared DMibReturnsPart removed), pinned: the annotation alone
// supplies the answer there.
// Round 340, thread-local finding 1: every walk applies the DMibReturnsPart
// parts on top of what it did before this work, and "an unknown position
// inside the object" covers whole records: a record written through the
// result may have put each of its members' values in any slot of fitting
// type inside the object; a record copied through the result may hold in
// each member anything of fitting type stored anywhere in it (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
struct CHolder { CPlain *m_p; CPlain *m_q; int m_i; };
struct COuter { CHolder m_A; CHolder m_B; };
TCFuture<int> fg_Suspend();
thread_local CPlain t_X;
inline CHolder &fg_A(COuter &_o) { return _o.m_A; }
inline CHolder &fg_APart(DMibReturnsPart() COuter &_o) ;
CHolder &fg_RefPartOf(DMibReturnsPart() COuter &_o);
CHolder &fg_RefOf(COuter &_o);
CHolder *fg_PartOf(DMibReturnsPart() CHolder *_p);
CHolder *fg_Of(CHolder *_p);
// A record written through the result, a visible body.
TCFuture<int> fg_Assign() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_A(Local) = Other; CPlain *p = Local.m_A.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_AssignPart() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_APart(Local) = Other; CPlain *p = Local.m_A.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES: :[[@LINE-1]]:167: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_AssignWritten() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; Local.m_A = Other; CPlain *p = Local.m_A.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:164: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// A record copied through the result, a visible body.
TCFuture<int> fg_Copy() { COuter Local{}; Local.m_A.m_p = &t_X; CHolder Copy = fg_A(Local); CPlain *p = Copy.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:148: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CopyPart() { COuter Local{}; Local.m_A.m_p = &t_X; CHolder Copy = fg_APart(Local); CPlain *p = Copy.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CopyWritten() { COuter Local{}; Local.m_A.m_p = &t_X; CHolder Copy = Local.m_A; CPlain *p = Copy.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:153: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// Declaration only.
TCFuture<int> fg_AssignDeclared() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_RefPartOf(Local) = Other; CPlain *p = Local.m_B.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 2cf11641e6c3) any slot of fitting type
// CHECK-MESSAGES: :[[@LINE-1]]:175: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_AssignDeclaredPlain() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_RefOf(Local) = Other; CPlain *p = Local.m_B.m_p; co_await fg_Suspend(); co_return p->m_Value; } // C (also at 2cf11641e6c3: what it refers to isn't told)
TCFuture<int> fg_AssignDeclaredWritten() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; Local.m_B = Other; CPlain *p = Local.m_B.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:172: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CopyDeclared() { CHolder Local{}; Local.m_q = &t_X; CHolder Copy = *fg_PartOf(&Local); CPlain *p = Copy.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 2cf11641e6c3) anything of fitting type in it
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CopyDeclaredPlain() { CHolder Local{}; Local.m_q = &t_X; CHolder Copy = *fg_Of(&Local); CPlain *p = Copy.m_p; co_await fg_Suspend(); co_return p->m_Value; } // C (also at 2cf11641e6c3)
TCFuture<int> fg_CopyDeclaredWritten() { CHolder Local{}; Local.m_q = &t_X; CHolder Copy = Local; CPlain *p = Copy.m_q; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// What has no member of fitting type reaches no slot.
struct CCount { int m_Count; };
CCount &fg_CountPart(DMibReturnsPart() COuter &_o);
TCFuture<int> fg_OtherType() { COuter Local{}; CCount Other{1}; fg_CountPart(Local) = Other; CPlain *p = Local.m_A.m_p; co_await fg_Suspend(); co_return p ? p->m_Value : 0; } // C
