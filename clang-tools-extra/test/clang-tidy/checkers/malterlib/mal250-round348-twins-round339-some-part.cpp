// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.annotated
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.plain
// RUN: diff %t.thread-local-storage.annotated %t.thread-local-storage.plain
// RUN: clang-tidy --checks='-*,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.coroutine-thread-local-reference.annotated
// RUN: clang-tidy --checks='-*,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.coroutine-thread-local-reference.plain
// RUN: diff %t.coroutine-thread-local-reference.annotated %t.coroutine-thread-local-reference.plain

// Round 348: the twins of mal250-round339-some-part.cpp, the property of the either/or
// design: with every function declared DMibReturnsPart that has a body the
// walk follows (the declaration-only and the virtual ones are made
// unannotated in both runs), the annotated and the unannotated run give
// identical reports.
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
CInner *fg_InnerDeclared( COuter *_p);
CInner *fg_InnerPlain(COuter *_p) { return &_p->m_Inner; }
CInner &fg_InnerReference(DMibReturnsPart() COuter &_Outer) { return _Outer.m_Inner; }
COuter *fg_Same(DMibReturnsPart() COuter *_p) { return _p; }
thread_local CPlain t_P;
CPlain *g_p;
// The member form.
TCFuture<int> fg_Member() { COuter Local{nullptr, {&t_P}}; CPlain *p = Local.f_Inner().m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 0303f031ecec)
TCFuture<int> fg_MemberObject() { COuter Local{nullptr, {&t_P}}; CPlain *p = Local.f_InnerObject().m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 0303f031ecec)
TCFuture<int> fg_MemberPlain() { COuter Local{nullptr, {&t_P}}; CPlain *p = Local.f_InnerPlain().m_p; co_await fg_Suspend(); co_return p->m_x; } // W
TCFuture<int> fg_MemberWritten() { COuter Local{nullptr, {&t_P}}; CPlain *p = Local.m_Inner.m_p; co_await fg_Suspend(); co_return p->m_x; } // W
void fg_StoreMember() { COuter Local{nullptr, {&t_P}}; g_p = Local.f_Inner().m_p; } // W (not reported by 0303f031ecec)
void fg_StoreMemberPlain() { COuter Local{nullptr, {&t_P}}; g_p = Local.f_InnerPlain().m_p; } // W
// The free-function form.
TCFuture<int> fg_Free() { COuter Local{nullptr, {&t_P}}; CPlain *p = fg_Inner(&Local)->m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 0303f031ecec)
TCFuture<int> fg_FreeDeclared() { COuter Local{nullptr, {&t_P}}; CPlain *p = fg_InnerDeclared(&Local)->m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 0303f031ecec)
TCFuture<int> fg_FreeReference() { COuter Local{nullptr, {&t_P}}; CPlain *p = fg_InnerReference(Local).m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 0303f031ecec)
TCFuture<int> fg_FreePlain() { COuter Local{nullptr, {&t_P}}; CPlain *p = fg_InnerPlain(&Local)->m_p; co_await fg_Suspend(); co_return p->m_x; } // W
TCFuture<int> fg_FreeElsewhere() { COuter Local{&t_P, {nullptr}}; CPlain *p = fg_Inner(&Local)->m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by 0303f031ecec) anything stored anywhere in the object
// The whole-object part, as before.
TCFuture<int> fg_Whole() { COuter Local{&t_P, {nullptr}}; CPlain *p = fg_Same(&Local)->m_p; co_await fg_Suspend(); co_return p->m_x; } // W
// A store through the part: what it writes can be any slot of its type in the
// object, also one read later by its own path.
struct CMixed { CPlain *m_p; int m_Count; };
struct CHolder { CPlain *m_pFirst; CMixed m_Mixed; };
CMixed *fg_Mixed(DMibReturnsPart() CHolder *_p) { return &_p->m_Mixed; }
TCFuture<int> fg_StoreThrough() { COuter Local{nullptr, {nullptr}}; fg_Inner(&Local)->m_p = &t_P; CPlain *p = Local.m_Inner.m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by e4c9b727d984)
TCFuture<int> fg_StoreThroughPlain() { COuter Local{nullptr, {nullptr}}; fg_InnerPlain(&Local)->m_p = &t_P; CPlain *p = Local.m_Inner.m_p; co_await fg_Suspend(); co_return p->m_x; } // W
TCFuture<int> fg_StoreThroughWritten() { COuter Local{nullptr, {nullptr}}; Local.m_Inner.m_p = &t_P; CPlain *p = Local.m_Inner.m_p; co_await fg_Suspend(); co_return p->m_x; } // W
TCFuture<int> fg_StoreSibling() { COuter Local{nullptr, {nullptr}}; fg_Inner(&Local)->m_p = &t_P; CPlain *p = Local.m_p; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by e4c9b727d984) which part isn't known
TCFuture<int> fg_StoreOtherType() { CHolder Local{nullptr, {nullptr, 0}}; fg_Mixed(&Local)->m_Count = 1; CPlain *p = Local.m_pFirst; co_await fg_Suspend(); co_return p->m_x; } // C an int written reaches no pointer slot
TCFuture<int> fg_StoreOtherTypeShared() { CHolder Local{nullptr, {nullptr, 0}}; fg_Mixed(&Local)->m_p = &t_P; CPlain *p = Local.m_pFirst; co_await fg_Suspend(); co_return p->m_x; } // W (not reported by e4c9b727d984)
void fg_StoreThroughGlobal() { COuter Local{nullptr, {nullptr}}; fg_Inner(&Local)->m_p = &t_P; g_p = Local.m_Inner.m_p; } // W
void fg_StoreThroughGlobalPlain() { COuter Local{nullptr, {nullptr}}; fg_InnerPlain(&Local)->m_p = &t_P; g_p = Local.m_Inner.m_p; } // W
void fg_StoreThroughGlobalWritten() { COuter Local{nullptr, {nullptr}}; Local.m_Inner.m_p = &t_P; g_p = Local.m_Inner.m_p; } // W
void fg_StoreOtherTypeGlobal() { CHolder Local{nullptr, {nullptr, 0}}; fg_Mixed(&Local)->m_Count = 1; g_p = Local.m_pFirst; } // C
