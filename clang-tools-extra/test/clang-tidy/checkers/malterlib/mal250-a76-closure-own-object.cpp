// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs

// Assignment 76, F1 of the real-code edit audit: a closure written in a member function of a holder's class that
// captures the holder's own `this` keeps the object the member function was called on, its caller's: it hands out
// nothing; the closure's body is judged as code of that class, by the phase of its own root (the definition: "not the
// object a member function was called on, its caller's"; "a closure written in [the holder's own class] is judged in
// its body"). The audit's probes P01 (an empty closure capturing a pimpl's this), P02 (capturing the actor pointer) and
// P03 (the actor's own this). W: reported; C: not.

#include "malterlib-actor-phase.h"

struct CApp;
struct CInternal
{
	CApp *m_pThis = nullptr;
	DMibActorEntries(Destroy) TCMap<int, int> m_Items;
	TCFunction<void ()> m_fKept;
	CInternal *m_pOther = nullptr;
	void f_Empty()
	{
		m_fKept = [this]
			{
			}
		; // C: P01
	}
	void f_Removes()
	{
		m_fKept = [this]
			{
				m_Items.f_Remove(1); // W: in the closure's body, not a phase
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'm_Items' is declared to lose entries only in Destroy, but is changed here {{.*}}
			}
		;
	}
	void f_Reads()
	{
		auto Cleanup = g_OnScopeExitShared / [this]
			{
				(void)m_Items.f_FindEqual(1);
			}
		; // C
	}
	void f_InitCapture()
	{
		m_fKept = [pThisUnsafe = this]
			{
				(void)pThisUnsafe->m_Items.f_FindEqual(1);
			}
		; // C: [pThisUnsafe = this] (the audit's A08)
	}
	void f_Nested()
	{
		m_fKept = [this]
			{
				TCFunction<void ()> fInner = [this]
					{
					}
				; // C: the closure's own `this` capture
			}
		;
	}
	void f_Other()
	{
		m_fKept = [pOther = m_pOther]
			{
			}
		; // C: another holder reached through a pointer loaded from memory: judged where its address was kept (LIM-1)
	}
};

struct CApp : CActor
{
	CInternal *mp_pInternal = nullptr;
	DMibActorEntries(Destroy) TCMap<int, int> mp_Items;
	TCFunction<void ()> mp_fKept;
	void f_Start()
	{
		mp_fKept = [this]
			{
			}
		; // C: P03
	}
};
