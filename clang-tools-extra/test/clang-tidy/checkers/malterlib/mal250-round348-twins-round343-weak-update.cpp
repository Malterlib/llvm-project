// RUN: clang-tidy --checks='-*,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.coroutine-thread-local-reference.annotated
// RUN: clang-tidy --checks='-*,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.coroutine-thread-local-reference.plain
// RUN: diff %t.coroutine-thread-local-reference.annotated %t.coroutine-thread-local-reference.plain
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.annotated
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.plain
// RUN: diff %t.thread-local-storage.annotated %t.thread-local-storage.plain

// Round 348: the twins of mal250-round343-weak-update.cpp, the property of the either/or
// design: with every function declared DMibReturnsPart that has a body the
// walk follows (the declaration-only and the virtual ones are made
// unannotated in both runs), the annotated and the unannotated run give
// identical reports.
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
	DMibReturnsPart(m_a) CPlain *&f_SlotMember() { return m_a[0]; }
	DMibReturnsPart() CPlain *&f_SlotObject() { return m_a[0]; }
	CPlain *&f_SlotPlain() { return m_a[0]; }
};
inline CArr *fg_PartBody(DMibReturnsPart() CArr *_p) { return _p; }
inline CArr *fg_Body(CArr *_p) { return _p; }
CArr *fg_PartDeclared( CArr *_p);
CArr *fg_Declared(CArr *_p);
// The member and the object form.
TCFuture<int> fg_Member() { CArr Local{}; Local.f_SlotMember() = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
TCFuture<int> fg_Object() { CArr Local{}; Local.f_SlotObject() = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
TCFuture<int> fg_Plain() { CArr Local{}; Local.f_SlotPlain() = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W
TCFuture<int> fg_Direct() { CArr Local{}; Local.m_a[0] = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W
// The free-function form with a body.
TCFuture<int> fg_FreeBody() { CArr Local{}; fg_PartBody(&Local)->m_a[0] = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
TCFuture<int> fg_FreeBodyPlain() { CArr Local{}; fg_Body(&Local)->m_a[0] = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W
void fg_StoreBody() { CArr Local{}; fg_PartBody(&Local)->m_a[0] = &t_X; g_p = Local.m_a[0]; } // W (not reported by cc714de033be)
void fg_StoreBodyPlain() { CArr Local{}; fg_Body(&Local)->m_a[0] = &t_X; g_p = Local.m_a[0]; } // W
void fg_StoreDirect() { CArr Local{}; Local.m_a[0] = &t_X; g_p = Local.m_a[0]; } // W
// Without a body: of the slot the part gives, what it is assigned may be in
// any slot of fitting type, also an element of an array; the unannotated
// twin gives the local to what can't be seen, which tells nothing.
CPlain *&fg_SlotPartDeclared( CArr &_o);
CPlain *&fg_SlotDeclared(CArr &_o);
TCFuture<int> fg_SlotDeclaredPart() { CArr Local{}; fg_SlotPartDeclared(Local) = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
TCFuture<int> fg_SlotDeclaredPlain() { CArr Local{}; fg_SlotDeclared(Local) = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // C
TCFuture<int> fg_FreeDeclared() { CArr Local{}; fg_PartDeclared(&Local)->m_a[0] = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
TCFuture<int> fg_FreeDeclaredPlain() { CArr Local{}; fg_Declared(&Local)->m_a[0] = &t_X; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // C
// A record written through a part into an array of records.
struct CHolder { CPlain *m_p; CPlain *m_q; int m_i; };
struct COuter { CHolder m_a[2]; };
CHolder &fg_ElementPart( COuter &_o);
inline CHolder &fg_ElementPartBody(DMibReturnsPart() COuter &_o) { return _o.m_a[1]; }
inline CHolder &fg_ElementBody(COuter &_o) { return _o.m_a[1]; }
TCFuture<int> fg_RecordPart() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_ElementPart(Local) = Other; CPlain *p = Local.m_a[0].m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
TCFuture<int> fg_RecordPartBody() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_ElementPartBody(Local) = Other; CPlain *p = Local.m_a[1].m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by cc714de033be)
TCFuture<int> fg_RecordBody() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; fg_ElementBody(Local) = Other; CPlain *p = Local.m_a[1].m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
TCFuture<int> fg_RecordDirect() { COuter Local{}; CHolder Other{&t_X, nullptr, 0}; Local.m_a[1] = Other; CPlain *p = Local.m_a[1].m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// A precise earlier write survives an unknown-position write of another value.
TCFuture<int> fg_SurvivesSlot() { CArr Local{}; Local.m_a[0] = &t_X; fg_SlotPartDeclared(Local) = &g_Shared; CPlain *p = Local.m_a[0]; co_await fg_Suspend(); co_return p->m_Value; } // W
TCFuture<int> fg_SurvivesMember() { CArr Local{}; Local.m_p = &t_X; fg_SlotPartDeclared(Local) = &g_Shared; CPlain *p = Local.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
TCFuture<int> fg_Survives() { CArr Local{}; Local.m_p = &t_X; fg_PartBody(&Local)->m_a[1] = &g_Shared; CPlain *p = Local.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
