// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 330, thread-local finding 1: every report given with DMibReturnsPart
// ignored is given with it honoured; the type rule is decided from the roots
// found without the parts. Each shape with its unannotated twin (lines
// marked // W must warn, // C must stay clean).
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
void fg_Store(CHolder &_Holder)
{
	g_pData = &fg_Get(_Holder); // W (not reported by c921b064707b) a by-value member
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pData'{{.*}}
	g_pData = &fg_GetTwin(_Holder); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pData'{{.*}}
	g_pData = fg_GetPointer(_Holder); // W (not reported by c921b064707b) a pointer member
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pData'{{.*}}
	g_pData = fg_GetPointerTwin(_Holder); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pData'{{.*}}
	g_pData = &fg_GetReference(_Holder); // W (not reported by c921b064707b) a reference member
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pData'{{.*}}
	g_pData = &fg_GetReferenceTwin(_Holder); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pData'{{.*}}
}
