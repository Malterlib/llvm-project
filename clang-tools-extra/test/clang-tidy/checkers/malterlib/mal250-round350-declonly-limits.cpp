// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 350, thread-local findings 1-3: shortfalls of the declaration-only
// DMibReturnsPart path against the direct access (the amended property: a
// goal, not a requirement), each next to its unannotated declaration-only
// twin (Plain), which was silent too (some Plain twins are reported since
// an unseen callee may give back what it is given:
// mal250-byvalue-unseen-thread-local.cpp), and the direct access. Fixed in the
// hand-over from the annotation to the existing flow: a place part read as
// each slot of fitting type anywhere in the record, by its path (a holder
// copy-constructed from another local, a holder through a pointer local), and
// an arrow read through a pointer to a part of another type, taken to the
// member (lines marked // W must report the store into g_p or the use after
// the suspension, // C must not; other stores are pinned).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; };
thread_local CPlain t_X;
CPlain *g_p;
struct CRef { CPlain *m_p; CPlain *m_q; };
struct CPair { CPlain *m_p; CPlain *m_q; };
struct CBig { CPair m_A; int m_n; DMibReturnsPart() CPair *f_Ptr(); CPair *f_PtrPlain(); };
CPlain *&fg_Slot(DMibReturnsPart() CRef &_r);
CPlain *&fg_SlotPlain(CRef &_r);
CPlain *&fg_SlotP(DMibReturnsPart() CRef *_p);
CPlain *&fg_SlotPPlain(CRef *_p);
CRef &fg_Rec(DMibReturnsPart() CRef &_r);
CRef &fg_RecPlain(CRef &_r);
CPair *fg_PtrP(DMibReturnsPart() CBig *_p);
CPair *fg_PtrPPlain(CBig *_p);
CPair &fg_RefP(DMibReturnsPart() CBig *_p);
CPair &fg_RefPPlain(CBig *_p);
CPair *fg_PtrR(DMibReturnsPart() CBig &_r);
CPair *fg_PtrRPlain(CBig &_r);
void fg_StCopy() { CRef L{nullptr, &t_X}; CRef M = L; g_p = fg_Slot(M); } // W (not reported by bfd9062ece88): 1: a holder copy-constructed from another local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:36: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:61: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoCopy() { CRef L{nullptr, &t_X}; CRef M = L; CPlain *p = fg_Slot(M); co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by bfd9062ece88): 1: a holder copy-constructed from another local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:45: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:121: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StCopyPlain() { CRef L{nullptr, &t_X}; CRef M = L; g_p = fg_SlotPlain(M); } // C: 1: a holder copy-constructed from another local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
TCFuture<int> fg_CoCopyPlain() { CRef L{nullptr, &t_X}; CRef M = L; CPlain *p = fg_SlotPlain(M); co_await fg_Suspend(); co_return p->m_Value; } // C: 1: a holder copy-constructed from another local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
void fg_StCopyDirect() { CRef L{nullptr, &t_X}; CRef M = L; g_p = M.m_q; } // W: 1: a holder copy-constructed from another local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:67: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoCopyDirect() { CRef L{nullptr, &t_X}; CRef M = L; CPlain *p = M.m_q; co_await fg_Suspend(); co_return p->m_Value; } // W: 1: a holder copy-constructed from another local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:51: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:122: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StCopyPointer() { CRef L{nullptr, &t_X}; CRef M = L; g_p = fg_SlotP(&M); } // W (not reported by bfd9062ece88): 1: its pointer form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:43: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:68: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoCopyPointer() { CRef L{nullptr, &t_X}; CRef M = L; CPlain *p = fg_SlotP(&M); co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by bfd9062ece88): 1: its pointer form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:52: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:130: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StCopyPointerPlain() { CRef L{nullptr, &t_X}; CRef M = L; g_p = fg_SlotPPlain(&M); } // C: 1: its pointer form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:48: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
TCFuture<int> fg_CoCopyPointerPlain() { CRef L{nullptr, &t_X}; CRef M = L; CPlain *p = fg_SlotPPlain(&M); co_await fg_Suspend(); co_return p->m_Value; } // C: 1: its pointer form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:57: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
void fg_StCopyPointerDirect() { CRef L{nullptr, &t_X}; CRef M = L; g_p = (&M)->m_q; } // W: 1: its pointer form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:49: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:74: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoCopyPointerDirect() { CRef L{nullptr, &t_X}; CRef M = L; CPlain *p = (&M)->m_q; co_await fg_Suspend(); co_return p->m_Value; } // W: 1: its pointer form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:58: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:133: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StCopyRecord() { CRef L{nullptr, &t_X}; CRef M = L; g_p = fg_Rec(M).m_q; } // W (not reported by bfd9062ece88): 1: the record form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:67: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoCopyRecord() { CRef L{nullptr, &t_X}; CRef M = L; CPlain *p = fg_Rec(M).m_q; co_await fg_Suspend(); co_return p->m_Value; } // C: 1: the record form, a limit against the direct access (STATE.md "Declaration-only DMibReturnsPart: limits against the direct access"), its Plain twin silent too
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:51: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
void fg_StCopyRecordPlain() { CRef L{nullptr, &t_X}; CRef M = L; g_p = fg_RecPlain(M).m_q; } // W: 1: the record form (an unseen callee may give back what it is given)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:47: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:72: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another threa{{.*}}
TCFuture<int> fg_CoCopyRecordPlain() { CRef L{nullptr, &t_X}; CRef M = L; CPlain *p = fg_RecPlain(M).m_q; co_await fg_Suspend(); co_return p->m_Value; } // C: 1: the record form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:56: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
void fg_StCopyRecordDirect() { CRef L{nullptr, &t_X}; CRef M = L; g_p = M.m_q; } // W: 1: the record form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:48: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:73: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoCopyRecordDirect() { CRef L{nullptr, &t_X}; CRef M = L; CPlain *p = M.m_q; co_await fg_Suspend(); co_return p->m_Value; } // W: 1: the record form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:57: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:128: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StPointerLocal() { CRef L{nullptr, &t_X}; CRef *pL = &L; g_p = fg_SlotP(pL); } // W: 2: a holder through a pointer local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:72: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoPointerLocal() { CRef L{nullptr, &t_X}; CRef *pL = &L; CPlain *p = fg_SlotP(pL); co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by bfd9062ece88): 2: a holder through a pointer local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:134: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StPointerLocalPlain() { CRef L{nullptr, &t_X}; CRef *pL = &L; g_p = fg_SlotPPlain(pL); } // W (an unseen callee may give back what it is given): 2: a holder through a pointer local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:49: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:77: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoPointerLocalPlain() { CRef L{nullptr, &t_X}; CRef *pL = &L; CPlain *p = fg_SlotPPlain(pL); co_await fg_Suspend(); co_return p->m_Value; } // C: 2: a holder through a pointer local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:58: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
void fg_StPointerLocalDirect() { CRef L{nullptr, &t_X}; CRef *pL = &L; g_p = pL->m_q; } // W: 2: a holder through a pointer local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:78: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoPointerLocalDirect() { CRef L{nullptr, &t_X}; CRef *pL = &L; CPlain *p = pL->m_q; co_await fg_Suspend(); co_return p->m_Value; } // W: 2: a holder through a pointer local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:59: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:135: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrow() { CBig Local{{&t_X, nullptr}, 0}; g_p = fg_PtrP(&Local)->m_p; } // W (not reported by bfd9062ece88): 3: an arrow read through a pointer to a part of another type
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:33: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:59: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrow() { CBig Local{{&t_X, nullptr}, 0}; CPlain *p = fg_PtrP(&Local)->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: 3: an arrow read through a pointer to a part of another type
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:129: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrowPlain() { CBig Local{{&t_X, nullptr}, 0}; g_p = fg_PtrPPlain(&Local)->m_p; } // W (an unseen callee may give back what it is given): 3: an arrow read through a pointer to a part of another type
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:38: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:64: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrowPlain() { CBig Local{{&t_X, nullptr}, 0}; CPlain *p = fg_PtrPPlain(&Local)->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (an unseen callee may give back what it is given): 3: an arrow read through a pointer to a part of another type
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:47: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:139: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrowDirect() { CBig Local{{&t_X, nullptr}, 0}; g_p = (&Local.m_A)->m_p; } // W: 3: an arrow read through a pointer to a part of another type
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:65: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrowDirect() { CBig Local{{&t_X, nullptr}, 0}; CPlain *p = (&Local.m_A)->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: 3: an arrow read through a pointer to a part of another type
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:48: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:132: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrowLocal() { CBig Local{{&t_X, nullptr}, 0}; CPair *pr = fg_PtrP(&Local); CPair *prPlain = fg_PtrPPlain(&Local); CPair *prDirect = &Local.m_A; g_p = pr->m_p; } // W (not reported by bfd9062ece88): 3: through a pointer local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:38: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:162: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrowLocal() { CBig Local{{&t_X, nullptr}, 0}; CPair *pr = fg_PtrP(&Local); CPair *prPlain = fg_PtrPPlain(&Local); CPair *prDirect = &Local.m_A; CPlain *p = pr->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: 3: through a pointer local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:47: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:219: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StArrowLocalPlain() { CBig Local{{&t_X, nullptr}, 0}; CPair *pr = fg_PtrP(&Local); CPair *prPlain = fg_PtrPPlain(&Local); CPair *prDirect = &Local.m_A; g_p = prPlain->m_p; } // W (an unseen callee may give back what it is given): 3: through a pointer local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:43: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:167: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrowLocalPlain() { CBig Local{{&t_X, nullptr}, 0}; CPair *pr = fg_PtrP(&Local); CPair *prPlain = fg_PtrPPlain(&Local); CPair *prDirect = &Local.m_A; CPlain *p = prPlain->m_p; co_await fg_Suspend(); co_return p->m_Value; } // C: 3: through a pointer local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:52: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
void fg_StArrowLocalDirect() { CBig Local{{&t_X, nullptr}, 0}; CPair *pr = fg_PtrP(&Local); CPair *prPlain = fg_PtrPPlain(&Local); CPair *prDirect = &Local.m_A; g_p = prDirect->m_p; } // W: 3: through a pointer local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoArrowLocalDirect() { CBig Local{{&t_X, nullptr}, 0}; CPair *pr = fg_PtrP(&Local); CPair *prPlain = fg_PtrPPlain(&Local); CPair *prDirect = &Local.m_A; CPlain *p = prDirect->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: 3: through a pointer local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:231: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StAddressOfReference() { CBig Local{{&t_X, nullptr}, 0}; g_p = (&fg_RefP(&Local))->m_p; } // W (not reported by bfd9062ece88): 3: the address of a reference result
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:46: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:72: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoAddressOfReference() { CBig Local{{&t_X, nullptr}, 0}; CPlain *p = (&fg_RefP(&Local))->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: 3: the address of a reference result
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:55: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:145: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StAddressOfReferencePlain() { CBig Local{{&t_X, nullptr}, 0}; g_p = (&fg_RefPPlain(&Local))->m_p; } // W (an unseen callee may give back what it is given): 3: the address of a reference result
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:51: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:77: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoAddressOfReferencePlain() { CBig Local{{&t_X, nullptr}, 0}; CPlain *p = (&fg_RefPPlain(&Local))->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (an unseen callee may give back what it is given): 3: the address of a reference result
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:60: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:155: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StAddressOfReferenceDirect() { CBig Local{{&t_X, nullptr}, 0}; g_p = (&Local.m_A)->m_p; } // W: 3: the address of a reference result
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:52: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:78: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoAddressOfReferenceDirect() { CBig Local{{&t_X, nullptr}, 0}; CPlain *p = (&Local.m_A)->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: 3: the address of a reference result
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:61: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:145: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StReferenceParameter() { CBig Local{{&t_X, nullptr}, 0}; g_p = fg_PtrR(Local)->m_p; } // W (not reported by bfd9062ece88): 3: a reference parameter
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:46: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:72: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoReferenceParameter() { CBig Local{{&t_X, nullptr}, 0}; CPlain *p = fg_PtrR(Local)->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: 3: a reference parameter
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:55: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:141: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StReferenceParameterPlain() { CBig Local{{&t_X, nullptr}, 0}; g_p = fg_PtrRPlain(Local)->m_p; } // W (an unseen callee may give back what it is given): 3: a reference parameter
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:51: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:77: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoReferenceParameterPlain() { CBig Local{{&t_X, nullptr}, 0}; CPlain *p = fg_PtrRPlain(Local)->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (an unseen callee may give back what it is given): 3: a reference parameter
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:60: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:151: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StReferenceParameterDirect() { CBig Local{{&t_X, nullptr}, 0}; g_p = (&Local.m_A)->m_p; } // W: 3: a reference parameter
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:52: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:78: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoReferenceParameterDirect() { CBig Local{{&t_X, nullptr}, 0}; CPlain *p = (&Local.m_A)->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: 3: a reference parameter
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:61: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:145: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StMemberForm() { CBig Local{{&t_X, nullptr}, 0}; g_p = Local.f_Ptr()->m_p; } // W (not reported by bfd9062ece88): 3: the member form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:38: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:64: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoMemberForm() { CBig Local{{&t_X, nullptr}, 0}; CPlain *p = Local.f_Ptr()->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: 3: the member form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:47: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:132: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StMemberFormPlain() { CBig Local{{&t_X, nullptr}, 0}; g_p = Local.f_PtrPlain()->m_p; } // W (not reported by bfd9062ece88): 3: the member form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:43: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:69: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoMemberFormPlain() { CBig Local{{&t_X, nullptr}, 0}; CPlain *p = Local.f_PtrPlain()->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: 3: the member form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:52: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:142: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
void fg_StMemberFormDirect() { CBig Local{{&t_X, nullptr}, 0}; g_p = (&Local.m_A)->m_p; } // W: 3: the member form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:70: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_CoMemberFormDirect() { CBig Local{{&t_X, nullptr}, 0}; CPlain *p = (&Local.m_A)->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: 3: the member form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:137: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
