// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 348, thread-local finding 1: in the declaration-only path a local
// reference, pointer or structured binding bound to a place-class
// DMibReturnsPart result reads and writes exactly as the inline form does:
// anything of fitting type stored anywhere in the object; a weak update. The
// callees have no body (lines marked // W must warn in one of the checks,
// // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; };
thread_local CPlain t_Plain;
CPlain *g_pOut;
struct CPair { CPlain *m_p; CPlain *m_q; };
struct CBig { CPair m_A; int m_n; };
CPair &fg_Ref(DMibReturnsPart() CPair &_Pair);
CPair &fg_Big(DMibReturnsPart() CBig &_Big);
struct CBox { CPair m_Pair; DMibReturnsPart(m_Pair) CPair &f_Pair(); };
void fg_Direct() { CPair Local{&t_Plain, nullptr}; CPair &r = Local; g_pOut = r.m_p; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:32: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:79: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_Reference() { CPair Local{&t_Plain, nullptr}; CPair &r = fg_Ref(Local); g_pOut = r.m_p; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:35: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:90: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_Inline() { CPair Local{&t_Plain, nullptr}; g_pOut = fg_Ref(Local).m_p; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:32: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:61: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_Pointer() { CPair Local{&t_Plain, nullptr}; CPair *pr = &fg_Ref(Local); g_pOut = pr->m_p; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:33: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:90: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_Binding() { CPair Local{&t_Plain, nullptr}; auto &[a, b] = fg_Ref(Local); g_pOut = a; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:33: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:92: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_SlotReference() { CPair Local{&t_Plain, nullptr}; CPlain *const &rp = fg_Ref(Local).m_p; g_pOut = rp; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:107: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_SubPart() { CBig Local{{&t_Plain, nullptr}, 0}; CPair &r = fg_Big(Local); g_pOut = r.m_p; } // W (not reported by 5714b1ede0bb)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:33: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:92: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_Member() { CBox Local{{&t_Plain, nullptr}}; CPair &r = Local.f_Pair(); g_pOut = r.m_p; } // W (not reported by 5714b1ede0bb)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:32: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:89: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_OtherSlot() { CPair Local{&t_Plain, nullptr}; CPair &r = fg_Ref(Local); g_pOut = r.m_q; } // W (not reported by 5714b1ede0bb): an unknown part, anything of fitting type in the object
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:35: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:90: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_Write() { CPair Local{nullptr, nullptr}; CPair &r = fg_Ref(Local); r.m_q = &t_Plain; g_pOut = Local.m_q; } // W a weak update
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:84: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:103: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
TCFuture<int> fg_CoReference() { CPair Local{&t_Plain, nullptr}; CPair &r = fg_Ref(Local); CPlain *p = r.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 5714b1ede0bb)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:46: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:144: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoPointer() { CPair Local{&t_Plain, nullptr}; CPair *pr = &fg_Ref(Local); CPlain *p = pr->m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 5714b1ede0bb): through a pointer to the part, read as the inline form
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:146: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoBinding() { CPair Local{&t_Plain, nullptr}; auto &[a, b] = fg_Ref(Local); CPlain *p = a; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 5714b1ede0bb)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:142: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoDirect() { CPair Local{&t_Plain, nullptr}; CPair &r = Local; CPlain *p = r.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:43: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:133: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoSubPart() { CBig Local{{&t_Plain, nullptr}, 0}; CPair &r = fg_Big(Local); CPlain *p = r.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 5714b1ede0bb)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:146: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoMember() { CBox Local{{&t_Plain, nullptr}}; CPair &r = Local.f_Pair(); CPlain *p = r.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 5714b1ede0bb)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:43: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:143: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoOtherSlot() { CPair Local{&t_Plain, nullptr}; CPair &r = fg_Ref(Local); CPlain *p = r.m_q; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 5714b1ede0bb): an unknown part
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:46: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:144: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoWrite() { CPair Local{nullptr, nullptr}; CPair &r = fg_Ref(Local); r.m_q = &t_Plain; CPlain *p = Local.m_q; co_await fg_Suspend(); co_return p->m_Value; } // W a weak update
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:95: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:161: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoPointerWrite() { CPair Local{nullptr, nullptr}; CPair *pr = &fg_Ref(Local); pr->m_q = &t_Plain; CPlain *p = Local.m_q; co_await fg_Suspend(); co_return p->m_Value; } // W a weak update through a pointer
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:106: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:172: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoPointerOther() { CPair Local{&t_Plain, nullptr}; CPair *pr = &fg_Ref(Local); CPlain *p = pr->m_q; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 5714b1ede0bb): an unknown part through a pointer
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:49: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:151: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// A reference or pointer to a pointer slot, also of a local itself, is a known
// gap of the coroutine check from before this work (the storage check reports
// each at the store).
TCFuture<int> fg_CoSlotDirect() { CPair Local{&t_Plain, nullptr}; CPlain *const &rp = Local.m_p; CPlain *p = rp; co_await fg_Suspend(); co_return p->m_Value; } // C the known gap, unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:47: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
TCFuture<int> fg_CoSlotReference() { CPair Local{&t_Plain, nullptr}; CPlain *const &rp = fg_Ref(Local).m_p; CPlain *p = rp; co_await fg_Suspend(); co_return p->m_Value; } // C as fg_CoSlotDirect
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
TCFuture<int> fg_CoSlotPointer() { CPair Local{&t_Plain, nullptr}; CPlain *const *pp = &fg_Ref(Local).m_p; CPlain *p = *pp; co_await fg_Suspend(); co_return p->m_Value; } // C as fg_CoSlotDirect
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:48: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
void fg_SlotPointer() { CPair Local{&t_Plain, nullptr}; CPlain *const *pp = &fg_Ref(Local).m_p; g_pOut = *pp; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:37: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:106: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
