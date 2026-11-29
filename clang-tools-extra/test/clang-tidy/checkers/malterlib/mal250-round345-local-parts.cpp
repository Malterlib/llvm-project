// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 345, thread-local finding 1: the local-variable half of the
// thread-local flow applies the DMibReturnsPart classification like the
// expression half: a local initialized from a call whose result is a
// by-value record or handle (the value class) holds what a copy of the
// argument would hold (of an unknown part of it when the types differ); a
// local copied from a place-class reference result alike (lines marked // W
// must warn in one of the checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; };
thread_local CPlain t_Plain;
CPlain *g_pOut;
// The handle.
struct CHandle { CHandle(CPlain *_p) : m_p(_p) {} CPlain *m_p; CPlain &operator * () const { return *m_p; } };
CHandle fg_Same(DMibReturnsPart() CHandle _Handle) { return _Handle; }
void fg_HandleDirect() { CHandle D = CHandle(&t_Plain); g_pOut = &*D; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:46: warning: a pointer to thread-local data is stored in the 'CHandle' made of it, which can outlive th{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:66: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_HandlePart() { CHandle D = fg_Same(CHandle(&t_Plain)); g_pOut = &*D; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:73: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_HandleInline() { g_pOut = &*fg_Same(CHandle(&t_Plain)); } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:35: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
// The plain record.
struct CInner { CInner(CPlain *_p) : m_p(_p) {} CPlain *m_p; };
CInner fg_Copy(DMibReturnsPart() CInner _Inner) { return _Inner; }
CInner fg_CopyDeclared(DMibReturnsPart() CInner _Inner);
CInner const &fg_Place(DMibReturnsPart() CInner const &_Inner) { return _Inner; }
void fg_RecordDirect() { CInner D = CInner(&t_Plain); g_pOut = D.m_p; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:64: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_RecordPart() { CInner D = fg_Copy(CInner(&t_Plain)); g_pOut = D.m_p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:71: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_RecordDeclared() { CInner D = fg_CopyDeclared(CInner(&t_Plain)); g_pOut = D.m_p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:83: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_RecordPlace() { CInner D = fg_Place(CInner(&t_Plain)); g_pOut = D.m_p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:73: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_RecordInline() { g_pOut = fg_Copy(CInner(&t_Plain)).m_p; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:35: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
// The named holder: a local given to it.
void fg_NamedDirect() { CInner C(&t_Plain); CInner D = C; g_pOut = D.m_p; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:34: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:68: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_NamedPart() { CInner C(&t_Plain); CInner D = fg_Copy(C); g_pOut = D.m_p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:32: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:75: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
// The member and the object form, and a holder of another type.
struct CPair { CPlain *m_p; };
CPair fg_CopyPair(DMibReturnsPart() CPair _Pair) { return _Pair; }
struct CBox
{
	CBox(CPlain *_p) : m_Pair{_p} {}
	CPair m_Pair;
	DMibReturnsPart(m_Pair) CPair f_Pair() const;
	DMibReturnsPart() CPair f_Whole() const;
};
CPair fg_FromBox(DMibReturnsPart() CBox const &_Box);
void fg_MemberDirect() { CBox B(&t_Plain); CPair I = B.m_Pair; g_pOut = I.m_p; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:33: warning: a pointer to thread-local data is stored in the 'CBox' made of it, which can outlive the e{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:73: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_MemberPart() { CBox B(&t_Plain); CPair I = B.f_Pair(); g_pOut = I.m_p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:31: warning: a pointer to thread-local data is stored in the 'CBox' made of it, which can outlive the e{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:73: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_MemberInline() { CBox B(&t_Plain); g_pOut = B.f_Pair().m_p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_ObjectPart() { CBox B(&t_Plain); CPair I = B.f_Whole(); g_pOut = I.m_p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:31: warning: a pointer to thread-local data is stored in the 'CBox' made of it, which can outlive the e{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:74: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_OtherType() { CBox B(&t_Plain); CPair I = fg_FromBox(B); g_pOut = I.m_p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:30: warning: a pointer to thread-local data is stored in the 'CBox' made of it, which can outlive the e{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:75: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
// The coroutine check, by a pointer taken before the suspension.
TCFuture<int> fg_CoHandlePart() { CHandle D = fg_Same(CHandle(&t_Plain)); CPlain *p = &*D; co_await fg_Suspend(); co_return p->m_Value; } // W (through the handle's operator *)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:125: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoHandleDirect() { CHandle D = CHandle(&t_Plain); CPlain *p = &*D; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:57: warning: a pointer to thread-local data is stored in the 'CHandle' made of it, which can outlive th{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:118: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoRecordPart() { CInner D = fg_Copy(CInner(&t_Plain)); CPlain *p = D.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:125: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoRecordDirect() { CInner D = CInner(&t_Plain); CPlain *p = D.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:55: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:118: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoMemberPart() { CBox B(&t_Plain); CPair I = B.f_Pair(); CPlain *p = I.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:42: warning: a pointer to thread-local data is stored in the 'CBox' made of it, which can outlive the e{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:127: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
TCFuture<int> fg_CoMemberDirect() { CBox B(&t_Plain); CPair I = B.m_Pair; CPlain *p = I.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the 'CBox' made of it, which can outlive the e{{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:127: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutin{{.*}}
// The sweep: every other way a call's result enters a local.
CPair fg_CopyPairDeclared(DMibReturnsPart() CPair _Pair);
struct CPairHolder { CPair m_Pair; };
void fg_Assigned() { CPair D{nullptr}; D = fg_CopyPair(CPair{&t_Plain}); g_pOut = D.m_p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:83: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_AssignedDirect() { CPair D{nullptr}; D = CPair{&t_Plain}; g_pOut = D.m_p; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:56: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:76: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_Extended() { CPair const &r = fg_CopyPair(CPair{&t_Plain}); g_pOut = r.m_p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:78: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_Bound() { auto [p] = fg_CopyPair(CPair{&t_Plain}); g_pOut = p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:69: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_Twice() { CPair D = fg_CopyPair(fg_CopyPair(CPair{&t_Plain})); g_pOut = D.m_p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:81: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_Element() { CPair A[1] = {fg_CopyPairDeclared(CPair{&t_Plain})}; g_pOut = A[0].m_p; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:83: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_HolderMember() { CPairHolder O{fg_CopyPairDeclared(CPair{&t_Plain})}; g_pOut = O.m_Pair.m_p; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:88: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
void fg_HolderMemberDirect() { CPairHolder O{CPair{&t_Plain}}; g_pOut = O.m_Pair.m_p; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:52: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expres{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:73: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
// A stated gap: an init capture made of such a call isn't followed (its direct twin is).
void fg_Captured() { [D = fg_CopyPair(CPair{&t_Plain})] { g_pOut = D.m_p; }(); } // C (a stated gap)
void fg_CapturedDirect() { [D = CPair{&t_Plain}] { g_pOut = D.m_p; }(); } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:61: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the e{{.*}}
