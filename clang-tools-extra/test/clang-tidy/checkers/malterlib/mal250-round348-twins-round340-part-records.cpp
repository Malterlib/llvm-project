// RUN: clang-tidy --checks='-*,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.coroutine-thread-local-reference.annotated
// RUN: clang-tidy --checks='-*,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.coroutine-thread-local-reference.plain
// RUN: diff %t.coroutine-thread-local-reference.annotated %t.coroutine-thread-local-reference.plain

// Round 348: the twins of mal250-round340-part-records.cpp, the property of the either/or
// design: with every function declared DMibReturnsPart that has a body the
// walk follows (the declaration-only and the virtual ones are made
// unannotated in both runs), the annotated and the unannotated run give
// identical reports.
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
inline CHolder &fg_APart(DMibReturnsPart() COuter &_o) { return _o.m_A; }
CHolder &fg_RefPartOf( COuter &_o);
CHolder &fg_RefOf(COuter &_o);
CHolder *fg_PartOf( CHolder *_p);
CHolder *fg_Of(CHolder *_p);
// A record written through the result, a visible body.
TCFuture<int> fg_Assign() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_A(Local) = Other; CPlain *p = Local.m_A.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
TCFuture<int> fg_AssignPart() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_APart(Local) = Other; CPlain *p = Local.m_A.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 2cf11641e6c3)
TCFuture<int> fg_AssignWritten() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; Local.m_A = Other; CPlain *p = Local.m_A.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// A record copied through the result, a visible body.
TCFuture<int> fg_Copy() { COuter Local{}; Local.m_A.m_p = &t_X; CHolder Copy = fg_A(Local); CPlain *p = Copy.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
TCFuture<int> fg_CopyPart() { COuter Local{}; Local.m_A.m_p = &t_X; CHolder Copy = fg_APart(Local); CPlain *p = Copy.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 2cf11641e6c3)
TCFuture<int> fg_CopyWritten() { COuter Local{}; Local.m_A.m_p = &t_X; CHolder Copy = Local.m_A; CPlain *p = Copy.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// Declaration only.
TCFuture<int> fg_AssignDeclared() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_RefPartOf(Local) = Other; CPlain *p = Local.m_B.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 2cf11641e6c3) any slot of fitting type
TCFuture<int> fg_AssignDeclaredPlain() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_RefOf(Local) = Other; CPlain *p = Local.m_B.m_p; co_await fg_Suspend(); co_return p->m_Value; } // C (also at 2cf11641e6c3: what it refers to isn't told)
TCFuture<int> fg_AssignDeclaredWritten() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; Local.m_B = Other; CPlain *p = Local.m_B.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
TCFuture<int> fg_CopyDeclared() { CHolder Local{}; Local.m_q = &t_X; CHolder Copy = *fg_PartOf(&Local); CPlain *p = Copy.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 2cf11641e6c3) anything of fitting type in it
TCFuture<int> fg_CopyDeclaredPlain() { CHolder Local{}; Local.m_q = &t_X; CHolder Copy = *fg_Of(&Local); CPlain *p = Copy.m_p; co_await fg_Suspend(); co_return p->m_Value; } // C (also at 2cf11641e6c3)
TCFuture<int> fg_CopyDeclaredWritten() { CHolder Local{}; Local.m_q = &t_X; CHolder Copy = Local; CPlain *p = Copy.m_q; co_await fg_Suspend(); co_return p->m_Value; } // W
// What has no member of fitting type reaches no slot.
struct CCount { int m_Count; };
CCount &fg_CountPart( COuter &_o);
TCFuture<int> fg_OtherType() { COuter Local{}; CCount Other{1}; fg_CountPart(Local) = Other; CPlain *p = Local.m_A.m_p; co_await fg_Suspend(); co_return p ? p->m_Value : 0; } // C
