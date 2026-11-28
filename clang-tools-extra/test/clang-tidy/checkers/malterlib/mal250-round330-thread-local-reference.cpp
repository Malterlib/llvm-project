// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 330, thread-local finding 1 in coroutine-thread-local-reference: each
// shape with its unannotated twin (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CData { int m_Value; };
struct CHolder { CData m_Data; CData *m_pData; CData &m_rData; };
CHolder &fg_Self(DMibReturnsPart() CHolder &_Holder);
CHolder &fg_SelfTwin(CHolder &_Holder);
CData &fg_Get(CHolder &_Holder) { return fg_Self(_Holder).m_Data; }
CData &fg_GetTwin(CHolder &_Holder) { return fg_SelfTwin(_Holder).m_Data; }
CData *fg_GetPointer(CHolder &_Holder) { return fg_Self(_Holder).m_pData; }
CData *fg_GetPointerTwin(CHolder &_Holder) { return fg_SelfTwin(_Holder).m_pData; }
CData &fg_GetReference(CHolder &_Holder) { return fg_Self(_Holder).m_rData; }
CData &fg_GetReferenceTwin(CHolder &_Holder) { return fg_SelfTwin(_Holder).m_rData; }
CData *g_pData;
TCFuture<int> fg_Hold(CHolder &_Holder)
{
	CData *p1 = &fg_Get(_Holder);
	CData *p2 = &fg_GetTwin(_Holder);
	CData *p3 = fg_GetPointer(_Holder);
	CData *p4 = fg_GetPointerTwin(_Holder);
	CData *p5 = &fg_GetReference(_Holder);
	CData *p6 = &fg_GetReferenceTwin(_Holder);
	co_await fg_Suspend();
	co_return p1->m_Value + p2->m_Value + p3->m_Value + p4->m_Value + p5->m_Value + p6->m_Value; // W each (p1, p3, p5 not reported by c921b064707b)
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'p1' refers to thread-local data{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: 'p2' refers to thread-local data{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:40: warning: 'p3' refers to thread-local data{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:54: warning: 'p4' refers to thread-local data{{.*}}
// CHECK-MESSAGES: :[[@LINE-5]]:68: warning: 'p5' refers to thread-local data{{.*}}
// CHECK-MESSAGES: :[[@LINE-6]]:82: warning: 'p6' refers to thread-local data{{.*}}
}
