// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=,UNION -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs

// Assignment 77, F1b (the coordinator's decision): a view captured by a closure is followed into the closure's body,
// never a hand-out by itself. Capturing a holder's address (here the actor's pimpl, owned through a unique owner) by
// copy or by a reference into a closure that leaves keeps nothing the check can't follow: the closure's root is seeded
// with what its maker gave the capture (D1a), and what the body does with it is judged there, by the body's place (in
// the phase of the function that made the closure). The obligation: the closure's every root is analysed with the
// seed; a closure whose root is refused (f_A10) or that has no root (f_A11) leaves the keeping reported at the
// capture. The audit's F1b lines (HostMonitor.cpp:62, SensorLocalStore_Write.cpp:24 / :113). W: reported; C: not.

#include "malterlib-actor-phase.h"

template <typename t_CType>
struct TCUniquePointer
{
	t_CType *operator -> () const;
	t_CType &operator * () const;
};
struct CL7 { DMibActorEntries(Destroy) TCMap<int, int> m_Items; };
struct CL6 { CL7 *m_pNext; };
struct CL5 { CL6 *m_pNext; };
struct CL4 { CL5 *m_pNext; };
struct CL3 { CL4 *m_pNext; };
struct CL2 { CL3 *m_pNext; };
struct CL1 { CL2 *m_pNext; };
struct CL0 { CL1 *m_pNext; };
struct CApp;
struct CInternal
{
	CL0 *m_pLinks = nullptr;
	CApp *m_pThis = nullptr;
	DMibActorEntries(Destroy) TCMap<int, int> m_Items;
	void f_Cleanup();
};
extern void (*g_fUnknown)(CInternal *_p);
CInternal *g_pKept = nullptr;

struct CApp : CActor
{
	TCUniquePointer<CInternal> mp_pInternal;
	TCFunction<void ()> mp_fKept;
	void f_A1()
	{
		auto &Internal = *mp_pInternal;
		mp_fKept = [&] { Internal.f_Cleanup(); }; // C
	}
	void f_A2()
	{
		auto &Internal = *mp_pInternal;
		mp_fKept = [=, pThis = &Internal]() mutable { (void)pThis->m_Items.f_FindEqual(1); }; // C
	}
	void f_A3()
	{
		auto &Internal = *mp_pInternal;
		mp_fKept = [pThis = &Internal]() { pThis->m_Items.f_Remove(1); }; // W (in the body)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
	}
	void f_A4()
	{
		auto &Internal = *mp_pInternal;
		mp_fKept = [pThis = &Internal]() { g_fUnknown(pThis); }; // W (in the body: given to code not known)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Items' is given away here, to 'g_fUnknown', where the che{{.*}}
	}
	void f_A5()
	{
		auto &Internal = *mp_pInternal;
		mp_fKept = [pThis = &Internal]() { g_pKept = pThis; }; // W (kept in the body)
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_Items' is kept here in memory that outlives 'f_A5', throu{{.*}}
	}
	void f_A6()
	{
		auto &Internal = *mp_pInternal;
		mp_fKept = [&] { Internal.m_Items.f_Remove(1); }; // W (in the body)
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
	}
	DMibActorPhase(Destroy) void f_A7()
	{
		auto &Internal = *mp_pInternal;
		mp_fKept = [&] { Internal.m_Items.f_Remove(1); }; // C (made in a phase function)
	}
	DMibActorPhase(Destroy) void f_A8()
	{
		auto &Internal = *mp_pInternal;
		mp_fKept = [pThis = &Internal]() { pThis->m_Items.f_Remove(1); }; // C (made in a phase function)
	}
	DMibActorPhase(Destroy) void f_A9()
	{
		auto &Internal = *mp_pInternal;
		mp_fKept = [pThis = &Internal]() { g_pKept = pThis; }; // C (made in a phase function: its body is of that phase, which may keep it)
	}
	void f_A10()
	{
		auto &Internal = *mp_pInternal;
		mp_fKept = [pThis = &Internal]() { pThis->m_pLinks->m_pNext->m_pNext->m_pNext->m_pNext->m_pNext->m_pNext->m_pNext->m_Items.f_Clear(); }; // W at the capture (the closure's root is refused; the walk reports the body's removal in the union)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is captured here by the lambda at line 95, which c{{.*}}
// CHECK-MESSAGES-UNION: :[[@LINE-2]]:38: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:38: warning: 'operator()' is not analysed by the malterlib checks because it uses a chain {{.*}}
	}
	void f_A11()
	{
		auto &Internal = *mp_pInternal;
		mp_fKept = [pThis = &Internal](auto...) { (void)pThis; }; // W at the capture (a generic closure with no specialization: no root)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is captured here by the lambda at line 103, which {{.*}}
	}
};
