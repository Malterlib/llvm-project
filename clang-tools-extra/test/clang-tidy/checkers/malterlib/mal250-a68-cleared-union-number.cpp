// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 68 item 3, reversed by Assignment 75 (the coordinator's decision on the definition audit): a store into a
// member of a number or enumeration type is no disturbance of DMibActorEntryCleared's pointer, but one into another
// member of a union that holds the pointer is: it writes the pointer's storage. Assignment 86 (NY9, the coordinator's
// decision): a pointer declared in an anonymous union names the member of the class around it and is credited; the
// store into the union's other member disturbs it (f_L1), and so does a store of a pointer between (f_L2).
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
		DMibActorEntryCleared(m_Map) CEntry *m_pEntry = nullptr; // (names CInternal's m_Map, NY9)
		unsigned long m_Bits;
	};
	DMibActorEntryCleared(m_Map) CEntry *m_pSecond = nullptr;
	CEntry *m_pOther = nullptr;
};
struct CApp : CActor
{
	CInternal *mp_pInternal = nullptr;
	void f_L1() { auto &I = *mp_pInternal; I.m_pEntry = nullptr; I.m_pSecond = nullptr; I.m_Bits = 8; I.m_Map.f_Remove(1); } // W (m_Bits writes m_pEntry's storage; m_pSecond cleared)
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: 'm_Map' loses an entry here, but 'm_pEntry', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:{{[0-9]+}}: warning: 'm_Map' loses an entry here, but 'm_pSecond', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_L2() { auto &I = *mp_pInternal; I.m_pEntry = nullptr; I.m_pSecond = nullptr; I.m_pOther = nullptr; I.m_Map.f_Remove(1); } // W (a store of a pointer between: both clearings disturbed)
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'm_Map' loses an entry here, but 'm_pEntry', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
// CHECK-MESSAGES: :[[@LINE-2]]:{{[0-9]+}}: warning: 'm_Map' loses an entry here, but 'm_pSecond', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
