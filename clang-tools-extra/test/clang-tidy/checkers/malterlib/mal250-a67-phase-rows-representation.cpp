// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 67 item 3 (the phase rows): the collection's representation is everything reachable under it without an
// entry step, through the dereferences of its own pointers too (the second review's A5): an address of what its own
// pointer member points to kept or given changeably is a view of its representation. W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CE { int m_V = 0; };
struct CPoolStorage { CE *m_pFirst = nullptr; int m_Count = 0; CPoolStorage *m_pNext = nullptr; };
struct CPoolBase { int mp_BaseCount = 0; };
// A listed node-stable container (TCPool by name) whose representation is in a base, a nested struct by value, and
// behind a pointer (a pimpl).
template <typename t_CValue>
struct TCPool : CPoolBase
{
	CPoolStorage mp_Storage;
	CPoolStorage *mp_pImpl = nullptr;
	t_CValue *f_Find(int _Key);
	void f_Clear();
};
void fg_SetInt(int *_pValue);
void fg_ReadInt(int const *_pValue);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CE> mp_Pool;
	int *mp_pKept = nullptr;
	int const *mp_pRead = nullptr;
	void f_N1() { mp_pKept = &mp_Pool.mp_BaseCount; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	void f_N2() { mp_pKept = &mp_Pool.mp_Storage.m_Count; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	void f_N3() { mp_Pool.mp_pImpl->m_Count = 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	void f_N4() { fg_SetInt(&mp_Pool.mp_pImpl->m_Count); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	void f_N5() { mp_pKept = &mp_Pool.mp_pImpl->m_Count; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	void f_N6() { fg_SetInt(&mp_Pool.f_Find(1)->m_V); } // C (an entry's payload)
	// Two dereferences deep.
	void f_N7() { mp_pKept = &mp_Pool.mp_pImpl->m_pNext->m_Count; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	// Only read: nothing.
	void f_N8() { mp_pRead = &mp_Pool.mp_pImpl->m_Count; fg_ReadInt(&mp_Pool.mp_pImpl->m_Count); } // W [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
// CHECK-MESSAGES: :[[@LINE-2]]:67: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
};
