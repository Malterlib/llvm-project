// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.annotated
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.plain
// RUN: diff %t.thread-local-storage.annotated %t.thread-local-storage.plain
// RUN: clang-tidy --checks='-*,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.coroutine-thread-local-reference.annotated
// RUN: clang-tidy --checks='-*,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.coroutine-thread-local-reference.plain
// RUN: diff %t.coroutine-thread-local-reference.annotated %t.coroutine-thread-local-reference.plain

// Round 348: the twins of mal250-round345-local-parts.cpp, the property of the either/or
// design: with every function declared DMibReturnsPart that has a body the
// walk follows (the declaration-only and the virtual ones are made
// unannotated in both runs), the annotated and the unannotated run give
// identical reports.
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
void fg_HandlePart() { CHandle D = fg_Same(CHandle(&t_Plain)); g_pOut = &*D; } // W (not reported by 9a278adf2dd9)
void fg_HandleInline() { g_pOut = &*fg_Same(CHandle(&t_Plain)); } // W
// The plain record.
struct CInner { CInner(CPlain *_p) : m_p(_p) {} CPlain *m_p; };
CInner fg_Copy(DMibReturnsPart() CInner _Inner) { return _Inner; }
CInner fg_CopyDeclared( CInner _Inner);
CInner const &fg_Place(DMibReturnsPart() CInner const &_Inner) { return _Inner; }
void fg_RecordDirect() { CInner D = CInner(&t_Plain); g_pOut = D.m_p; } // W
void fg_RecordPart() { CInner D = fg_Copy(CInner(&t_Plain)); g_pOut = D.m_p; } // W (not reported by 9a278adf2dd9)
void fg_RecordDeclared() { CInner D = fg_CopyDeclared(CInner(&t_Plain)); g_pOut = D.m_p; } // W (not reported by 9a278adf2dd9)
void fg_RecordPlace() { CInner D = fg_Place(CInner(&t_Plain)); g_pOut = D.m_p; } // W (not reported by 9a278adf2dd9); known silent real defect: waits for the shared type function
void fg_RecordInline() { g_pOut = fg_Copy(CInner(&t_Plain)).m_p; } // W
// The named holder: a local given to it.
void fg_NamedDirect() { CInner C(&t_Plain); CInner D = C; g_pOut = D.m_p; } // W
void fg_NamedPart() { CInner C(&t_Plain); CInner D = fg_Copy(C); g_pOut = D.m_p; } // W (not reported by 9a278adf2dd9)
void fg_NamedInline() { CInner C(&t_Plain); g_pOut = fg_Copy(C).m_p; } // W (not reported by c7922575a7de): as through a local
void fg_NamedInlineDirect() { CInner C(&t_Plain); g_pOut = C.m_p; } // W
// The member and the object form, and a holder of another type.
struct CPair { CPlain *m_p; };
CPair fg_CopyPair(DMibReturnsPart() CPair _Pair) { return _Pair; }
struct CBox
{
	CBox(CPlain *_p) : m_Pair{_p} {}
	CPair m_Pair;
	 CPair f_Pair() const;
	 CPair f_Whole() const;
};
CPair fg_FromBox( CBox const &_Box);
void fg_MemberDirect() { CBox B(&t_Plain); CPair I = B.m_Pair; g_pOut = I.m_p; } // W
void fg_MemberPart() { CBox B(&t_Plain); CPair I = B.f_Pair(); g_pOut = I.m_p; } // W (not reported by 9a278adf2dd9)
void fg_MemberInline() { CBox B(&t_Plain); g_pOut = B.f_Pair().m_p; } // W (not reported by 9a278adf2dd9)
void fg_ObjectPart() { CBox B(&t_Plain); CPair I = B.f_Whole(); g_pOut = I.m_p; } // W (not reported by 9a278adf2dd9)
void fg_OtherType() { CBox B(&t_Plain); CPair I = fg_FromBox(B); g_pOut = I.m_p; } // W (not reported by 9a278adf2dd9)
void fg_OtherTypeInline() { CBox B(&t_Plain); g_pOut = fg_FromBox(B).m_p; } // W (not reported by c7922575a7de): an unknown part of B, as through a local
void fg_OtherTypeDirect() { CBox B(&t_Plain); g_pOut = B.m_Pair.m_p; } // W
// The coroutine check, by a pointer taken before the suspension.
TCFuture<int> fg_CoHandlePart() { CHandle D = fg_Same(CHandle(&t_Plain)); CPlain *p = &*D; co_await fg_Suspend(); co_return p->m_Value; } // W (through the handle's operator *)
TCFuture<int> fg_CoHandleDirect() { CHandle D = CHandle(&t_Plain); CPlain *p = &*D; co_await fg_Suspend(); co_return p->m_Value; } // W
TCFuture<int> fg_CoRecordPart() { CInner D = fg_Copy(CInner(&t_Plain)); CPlain *p = D.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 9a278adf2dd9)
TCFuture<int> fg_CoRecordDirect() { CInner D = CInner(&t_Plain); CPlain *p = D.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
TCFuture<int> fg_CoMemberPart() { CBox B(&t_Plain); CPair I = B.f_Pair(); CPlain *p = I.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 9a278adf2dd9)
TCFuture<int> fg_CoMemberDirect() { CBox B(&t_Plain); CPair I = B.m_Pair; CPlain *p = I.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// The sweep: every other way a call's result enters a local.
CPair fg_CopyPairDeclared( CPair _Pair);
struct CPairHolder { CPair m_Pair; };
void fg_Assigned() { CPair D{nullptr}; D = fg_CopyPair(CPair{&t_Plain}); g_pOut = D.m_p; } // W (not reported by 9a278adf2dd9)
void fg_AssignedDirect() { CPair D{nullptr}; D = CPair{&t_Plain}; g_pOut = D.m_p; } // W
void fg_Extended() { CPair const &r = fg_CopyPair(CPair{&t_Plain}); g_pOut = r.m_p; } // W (not reported by 9a278adf2dd9)
void fg_Bound() { auto [p] = fg_CopyPair(CPair{&t_Plain}); g_pOut = p; } // W (not reported by 9a278adf2dd9)
void fg_Twice() { CPair D = fg_CopyPair(fg_CopyPair(CPair{&t_Plain})); g_pOut = D.m_p; } // W (not reported by 9a278adf2dd9)
void fg_Element() { CPair A[1] = {fg_CopyPairDeclared(CPair{&t_Plain})}; g_pOut = A[0].m_p; } // W
void fg_HolderMember() { CPairHolder O{fg_CopyPairDeclared(CPair{&t_Plain})}; g_pOut = O.m_Pair.m_p; } // W (not reported by 9a278adf2dd9)
void fg_HolderMemberDirect() { CPairHolder O{CPair{&t_Plain}}; g_pOut = O.m_Pair.m_p; } // W
// An init capture made of such a call is a local initialized from it.
void fg_Captured() { [D = fg_CopyPair(CPair{&t_Plain})] { g_pOut = D.m_p; }(); } // W (not reported by c7922575a7de)
void fg_CapturedLocal() { CPair L = fg_CopyPair(CPair{&t_Plain}); [D = L] { g_pOut = D.m_p; }(); } // W
void fg_CapturedDirect() { [D = CPair{&t_Plain}] { g_pOut = D.m_p; }(); } // W
// Left for MAL-244: a conditional between two records isn't followed, with or without the annotation (it predates this work).
void fg_Conditional(bool _b) { CPair D = _b ? fg_CopyPair(CPair{&t_Plain}) : CPair{nullptr}; g_pOut = D.m_p; } // C (a known gap)
void fg_ConditionalDirect(bool _b) { CPair D = _b ? CPair{&t_Plain} : CPair{nullptr}; g_pOut = D.m_p; } // C (a known gap)
// The three in the coroutine check, each next to its through-a-local twin and the direct form.
TCFuture<int> fg_CoNamedInline() { CInner C(&t_Plain); CPlain *p = fg_Copy(C).m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by c7922575a7de)
TCFuture<int> fg_CoNamedLocal() { CInner C(&t_Plain); CInner D = fg_Copy(C); CPlain *p = D.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 9a278adf2dd9)
TCFuture<int> fg_CoNamedDirect() { CInner C(&t_Plain); CPlain *p = C.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
TCFuture<int> fg_CoOtherInline() { CBox B(&t_Plain); CPlain *p = fg_FromBox(B).m_p; co_await fg_Suspend(); co_return p->m_Value; } // C a known gap of this check: a member two levels deep in a temporary isn't followed, as of its unannotated twin below
TCFuture<int> fg_CoTemporaryCopy() { CBox B(&t_Plain); CPlain *p = CBox(B).m_Pair.m_p; co_await fg_Suspend(); co_return p->m_Value; } // C the same gap, unannotated
struct CFlat { CFlat(CPlain *_p) : m_p(_p) {} CPlain *m_p; int m_Count = 0; };
CPair fg_FromFlat( CFlat const &_Flat);
TCFuture<int> fg_CoFlatInline() { CFlat B(&t_Plain); CPlain *p = fg_FromFlat(B).m_p; co_await fg_Suspend(); co_return p->m_Value; } // W an unknown part of B
TCFuture<int> fg_CoFlatLocal() { CFlat B(&t_Plain); CPair I = fg_FromFlat(B); CPlain *p = I.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 9a278adf2dd9)
TCFuture<int> fg_CoFlatDirect() { CFlat B(&t_Plain); CPlain *p = B.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
TCFuture<int> fg_CoOtherLocal() { CBox B(&t_Plain); CPair I = fg_FromBox(B); CPlain *p = I.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W (not reported by 9a278adf2dd9)
TCFuture<int> fg_CoOtherDirect() { CBox B(&t_Plain); CPlain *p = B.m_Pair.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
TCFuture<int> fg_CoCaptured() { return [D = fg_CopyPair(CPair{&t_Plain})]() -> TCFuture<int> { CPlain *p = D.m_p; co_await fg_Suspend(); co_return p->m_Value; }(); } // W (not reported by c7922575a7de)
TCFuture<int> fg_CoCapturedDirect() { return [D = CPair{&t_Plain}]() -> TCFuture<int> { CPlain *p = D.m_p; co_await fg_Suspend(); co_return p->m_Value; }(); } // W
