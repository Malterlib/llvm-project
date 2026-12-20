// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A data member of the collection named is reported (its representation, names rule N1f), also where the value read is
// discarded (`(void)mp_Pool.mp_Count;`, an expression statement), where no instruction reads it. And a view of the
// representation that a function no list classifies gives is followed where the call has authority (a function of the
// phases): keeping it or giving it on is a lost annotation whatever the authority (D17, 2(d)). W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CE { int m_V = 0; };
struct CPoolStorage { int m_Count = 0; };
template <typename t_CValue>
struct TCPool
{
	int mp_Count = 0;
	CPoolStorage *mp_pImpl = nullptr;
	t_CValue *mp_pFirst = nullptr;
	t_CValue *f_Find(int _Key);
	int &f_CountRef() { return mp_Count; }
	int *f_SizePtr() { return &mp_Count; }
	t_CValue **f_FirstSlot() { return &mp_pFirst; }
};
void fg_TakeIntPtr(int *_pValue);
int *g_pKeptInt = nullptr;
CE **g_ppKeptFirst = nullptr;
struct CH
{
	DMibActorEntries(Destroy) TCPool<CE> m_Pool;
};
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CE> mp_Pool;
	CH mp_H;
	void f_This() { (void)this->mp_Pool.mp_Count; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	void f_Member() { (void)mp_Pool.mp_Count; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	void f_Statement() { mp_Pool.mp_Count; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	void f_Holder() { (void)mp_H.m_Pool.mp_Count; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	void f_LocalCopy()
	{
		auto LocalCopy = mp_H;
		(void)LocalCopy.m_Pool.mp_Count; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	}
	void f_Impl() { (void)mp_Pool.mp_pImpl->m_Count; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	void f_Entry() { (void)mp_Pool.f_Find(1)->m_V; } // C (an entry's payload)
	DMibActorPhase(Destroy) void fp_PhaseRead() { (void)mp_Pool.mp_Count; } // W: authority doesn't cover the representation
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	DMibActorPhase(Destroy) void fp_Given() { fg_TakeIntPtr(mp_H.m_Pool.f_SizePtr()); } // W: given to an undeclared parameter
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_Pool' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_TakeIntPtr', whose parameter '_pValue', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) void fp_KeptCount() { auto &rPool = mp_Pool; g_pKeptInt = &rPool.f_CountRef(); } // W: kept in a global
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it is bound here to 'g_pKeptInt', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) void fp_KeptSlot() { g_ppKeptFirst = mp_Pool.f_FirstSlot(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it is bound here to 'g_ppKeptFirst', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) void fp_UsedLocally() { int *pCount = mp_Pool.f_SizePtr(); (void)pCount; } // C: not kept, not given
};
