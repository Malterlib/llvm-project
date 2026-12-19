// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The local rule's own object (D13, extended): what a pointer member declared DMibOwnedPart (or an element of an array
// of such pointers) points to is a part of its object, by name or through a never-repointed local, a reference or a
// capture taken from it; reaching continues through DMibOwnedPart members of what was reached. A raw pointer member's
// pointee stays any object (D5). W: reported, C: clean.
#include "malterlib-actor-phase.h"

using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;

struct CPart
{
	DMibActorEntries(Destroy) CMap m_Items;
	DMibOwnedPart CPart *m_pNext = nullptr;
	CPart *m_pRawNext = nullptr;
};

struct CApp : CPhaseActor
{
	DMibOwnedPart CPart *mp_pPart = nullptr;
	CPart *mp_pRaw = nullptr;
	DMibOwnedPart CPart *mp_Parts[2] = {};
	CApp *mp_pOther = nullptr;

	DMibActorPhase(Destroy) void fp_Owned() { mp_pPart->m_Items.f_Clear(); } // C
	DMibActorPhase(Destroy) void fp_Raw() { mp_pRaw->m_Items.f_Clear(); } // W: not declared a part
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void fp_Other() { mp_pOther->mp_pPart->m_Items.f_Clear(); } // W: a part of another object
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void fp_TwoLevels() { mp_pPart->m_pNext->m_Items.f_Clear(); } // C: the root, then a node's link
	DMibActorPhase(Destroy) void fp_RawLink() { mp_pPart->m_pRawNext->m_Items.f_Clear(); } // W: a raw link of a part
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void fp_Array() { mp_Parts[1]->m_Items.f_Clear(); } // C
	DMibActorPhase(Destroy) void fp_Local() { CPart *pPart = mp_pPart; pPart->m_Items.f_Clear(); } // C
	DMibActorPhase(Destroy) void fp_Reference() { CPart &Part = *mp_pPart; Part.m_Items.f_Clear(); } // C
	DMibActorPhase(Destroy) void fp_Capture() { CPart *pPart = mp_pPart; [&] { pPart->m_Items.f_Clear(); }(); } // C
	DMibActorPhase(Destroy) void fp_Repointed(CPart *_pOther) { CPart *pPart = mp_pPart; pPart = _pOther; pPart->m_Items.f_Clear(); } // W: re-pointed before the removal
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_Normal() { mp_pPart->m_Items.f_Clear(); } // W: not in a function of Destroy
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};
