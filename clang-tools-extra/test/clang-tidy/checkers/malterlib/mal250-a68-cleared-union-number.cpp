// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 68 item 3, reversed by Assignment 75 (the coordinator's decision on the definition audit): a store into a
// member of a number or enumeration type is no disturbance of DMibActorEntryCleared's pointer, but one into another
// member of a union that holds the pointer is: it writes the pointer's storage. A pointer declared in an anonymous union
// is still refused (the anonymous union declares no m_Map, below), so nothing verifies m_pEntry and f_L1 stays
// unreported; crediting it is a decision of its own (the hand-over of Assignment 75). Both engines share the check.
// W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CEntry { int m_Value = 0; };
struct CInternal : CActorInternal
{
	CInternal() = default;
	CInternal(CInternal const &) = delete;
	CInternal &operator=(CInternal const &) = delete;
	TCMap<int, CEntry> m_Map;
	union
	{
		DMibActorEntryCleared(m_Map) CEntry *m_pEntry = nullptr; // (the anonymous union declares no m_Map: a misuse, as in the review's case)
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_pEntry' is declared to be cleared with the entry of 'm_Map' it points to {{.*}}
		unsigned long m_Bits;
	};
	DMibActorEntryCleared(m_Map) CEntry *m_pSecond = nullptr;
	CEntry *m_pOther = nullptr;
};
struct CApp : CActor
{
	CInternal *mp_pInternal = nullptr;
	void f_L1() { auto &I = *mp_pInternal; I.m_pEntry = nullptr; I.m_pSecond = nullptr; I.m_Bits = 8; I.m_Map.f_Remove(1); } // C (m_pEntry refused, m_pSecond cleared)
	void f_L2() { auto &I = *mp_pInternal; I.m_pEntry = nullptr; I.m_pSecond = nullptr; I.m_pOther = nullptr; I.m_Map.f_Remove(1); } // W (a store of a pointer between: m_pSecond's clearing disturbed)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Map' loses an entry here in 'f_L2', but 'm_pSecond'{{.*}}
};
