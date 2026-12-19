// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugNoNamedOwnObject: true, malterlib-coroutine-actor-reference.DebugNoNamedOwnObject: true}}" -- -I %S/Inputs

// Assignment 50 item 3: the own object by DECLARATION. DMibOwnActor on a pointer or reference parameter, or a pointer or
// reference data member, says it is the actor its function or object works for: credited as the own object
// (provenOwnObject), verified where it is given (each argument of a call or construction, also through fg_Construct, and
// each store into the member: the own object of the code that gives it or what that object holds by value, as the calls
// of a static or free phase function are verified (isOwnActorObject), or null). The names the checks still trust (a
// `_pThis` parameter of a static or free phase function or of a helper's constructor, a hand-written `m_pThis` of a
// helper) stay for the other checks until the real tree carries the declarations; the second run turns them off
// (DebugNoNamedOwnObject). The collection rule takes the own object by declarations only (D5), the same in both runs.
// W: reported; C: clean.

#include "malterlib-actor-phase.h"

using CMap = NMib::NContainer::TCMap<int, int>;

namespace NMib
{
	// A model of Malterlib's construction helpers (Malterlib_Memory_Construct.hpp): fg_Construct keeps what it is
	// given, `TCConstruct<void, ...>`, and the holder it converts to constructs its class through fg_ConstructObject;
	// fg_Construct<T> names the class, `TCConstruct<T, ...>`.
	template <typename tf_CObject, typename tf_CParam> tf_CObject *fg_ConstructObject(int _Allocator, tf_CParam &&p_Param)
	{
		return new tf_CObject(static_cast<tf_CParam &&>(p_Param));
	}
	template <typename t_CType, typename t_CParam> struct TCConstruct
	{
		t_CParam &m_Param;
		template <typename tf_CObject> tf_CObject *fp_Create() { return fg_ConstructObject<tf_CObject>(0, m_Param); }
	};
	template <typename tf_CParam> TCConstruct<void, tf_CParam> fg_Construct(tf_CParam &&p_Param) { return {p_Param}; }
	template <typename tf_CType, typename tf_CParam> TCConstruct<tf_CType, tf_CParam> fg_Construct(tf_CParam &&p_Param) { return {p_Param}; }
	template <typename t_CObject> struct TCUniquePointer
	{
		template <typename tf_CParam> TCUniquePointer(TCConstruct<void, tf_CParam> &&_Construct) : m_p(_Construct.template fp_Create<t_CObject>()) {}
		t_CObject *m_p;
	};
}

namespace NOwnActor
{
	struct CApp;
	DMibActorPhase(Destroy) void fg_ClearDeclared(DMibOwnActor CApp *_pThis);
	DMibActorPhase(Destroy) void fg_ClearNamed(CApp *_pThis);
	// The actor's state, not an actor class: a `_pThis` of it is the own object by its name only (K1).
	struct CState
	{
		DMibActorEntries(Destroy) CMap mp_Items;
	};
	DMibActorPhase(Destroy) void fg_ClearStateDeclared(DMibOwnActor CState *_pThis);
	DMibActorPhase(Destroy) void fg_ClearStateNamed(CState *_pThis);

	// A helper made with the actor it works for, its member and its constructor's parameter declared.
	struct CInternal
	{
		CInternal(DMibOwnActor CApp *_pThis) : m_pThis(_pThis) {} // C: a declared parameter stored
		DMibActorPhase(Destroy) void f_Destroy();
		DMibOwnActor CApp *m_pThis = nullptr; // C: null
	};
	// The same, not declared: its member is the own object by its name only.
	struct CInternalNamed
	{
		CInternalNamed(CApp *_pThis) : m_pThis(_pThis) {}
		DMibActorPhase(Destroy) void f_Destroy();
		CApp *m_pThis = nullptr;
	};
	// A declared member stored from a parameter that isn't declared: reported at the store.
	struct CBadInternal
	{
		CBadInternal(CApp *_pApp) : m_pThis(_pApp) {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored{{.*}}
		DMibOwnActor CApp *m_pThis;
	};
	// A guard made in braces.
	struct CGuard
	{
		DMibOwnActor CApp *m_pThis;
		DMibActorPhase(Destroy) void f_Destroy();
	};
	void fg_Repoint(CApp *&_pApp);

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Map;
		CState m_State;
		bool m_bChoose = false;
		DMibActorPhase(Destroy) void f_Destroy()
		{
			fg_ClearStateDeclared(&m_State); // C: what the own object holds by value
			fg_ClearStateNamed(&m_State); // C
			CState Local;
			fg_ClearStateDeclared(m_bChoose ? &m_State : &Local); // C: a local isn't the actor (the phase rule accepts it)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_pThis' is declared to be the actor its function works for (DMibOwnActor), but what is given{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: '_pThis' of the phase function 'fg_ClearStateDeclared', which may act on what it is given in that phase, is given here what isn't shown to be this actor's own (it holds 'mp_Items') (names rule D6)
			fg_ClearStateNamed(m_bChoose ? &m_State : &Local); // C // STOPPED (the switch): the local rule reports it; the mark says C
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: '_pThis' of the phase function 'fg_ClearStateNamed', which may act on what it is given in that phase, is given here what isn't shown to be this actor's own (it holds 'mp_Items') (names rule D6)
			fg_ClearDeclared(this); // C
			fg_ClearNamed(this); // C
			CInternal Internal(this); // C
			CGuard Guard{this}; // C
			Guard.m_pThis = this; // C
			Guard.m_pThis = nullptr; // C
			NMib::TCUniquePointer<CInternal> pInternal(NMib::fg_Construct(this)); // C
			(void)NMib::fg_Construct<CInternal>(this); // C: the class named
		}
		DMibActorPhase(Destroy) void f_GivenOther(CApp *_pOther)
		{
			fg_ClearDeclared(_pOther); // W: another actor given to a declared parameter (also the phase rule's call)
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_pThis' is declared to be the actor its function works for (DMibOwnActor), but what is given{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:21: warning: 'fg_ClearDeclared' runs only in the Destroy phase of its actor, but is given another object here{{.*}}
			fg_ClearStateDeclared(&_pOther->m_State); // W: another actor's state (also the phase rule's call)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_pThis' is declared to be the actor its function works for (DMibOwnActor), but what is given{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: 'fg_ClearStateDeclared' runs only in the Destroy phase of its actor, but is given another object here{{.*}}
			CInternal Internal(_pOther); // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: '_pThis' is declared to be the actor its function works for (DMibOwnActor), but what is given{{.*}}
			CGuard Guard{_pOther}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored{{.*}}
			Guard.m_pThis = _pOther; // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored{{.*}}
			fg_Repoint(Guard.m_pThis); // W: changed where what it is set to can't be told
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but is changed{{.*}}
			NMib::TCUniquePointer<CInternal> pInternal(NMib::fg_Construct(_pOther)); // W: through fg_Construct
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_pThis' is declared to be the actor its function works for (DMibOwnActor), but what is given{{.*}}
			(void)NMib::fg_Construct<CInternal>(_pOther); // W: the class named
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_pThis' is declared to be the actor its function works for (DMibOwnActor), but what is given{{.*}}
			(void)NMib::fg_Construct<CMap>(_pOther); // C: a class without a parameter declared so
		}
		void f_Formed()
		{
			auto pClear = &fg_ClearDeclared; // W: a call through the pointer isn't verified (also the phase rule's)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'fg_ClearDeclared' runs only in the Destroy phase of its actor, but a pointer to it is taken here{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:19: warning: a pointer to 'fg_ClearDeclared' is formed, whose parameter '_pThis' is declared{{.*}}
			(void)pClear;
		}
	};

	// K1: a parameter of a free phase function.
	DMibActorPhase(Destroy) void fg_ClearDeclared(DMibOwnActor CApp *_pThis) { _pThis->mp_Map.f_Clear(); } // C: by declaration
	// C in both runs: a pointer to an actor class given to a free function is the object it is given (isActorObjectParameter,
	// its calls verified by the phase rule), not by its name.
	DMibActorPhase(Destroy) void fg_ClearNamed(CApp *_pThis) { _pThis->mp_Map.f_Clear(); }
	DMibActorPhase(Destroy) void fg_ClearStateDeclared(DMibOwnActor CState *_pThis) { _pThis->mp_Items.f_Clear(); } // C: by declaration
	DMibActorPhase(Destroy) void fg_ClearStateNamed(CState *_pThis) { _pThis->mp_Items.f_Clear(); } // C: a phase function's parameter (D6), in both runs [switch R2: reported where the rule puts it]
	// K3: a member of a helper.
	void CInternal::f_Destroy() { m_pThis->mp_Map.f_Clear(); } // W: by declaration [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void CInternalNamed::f_Destroy() { m_pThis->mp_Map.f_Clear(); } // W: a pointer member's pointee is any object (D5)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void CGuard::f_Destroy() { m_pThis->mp_Map.f_Clear(); } // W: by declaration [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)

	// A copy of a helper whose member is declared: the copy's member is stored by the class's copy constructor (here the
	// implicit one, defined where it is used) from an object that may be another actor's helper: reported once, at the
	// class. A helper that can't be copied isn't.
	struct CCopied // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored{{.*}}
	{
		CCopied(DMibOwnActor CApp *_pThis) : m_pThis(_pThis) {}
		DMibOwnActor CApp *m_pThis;
	};
	inline void fg_Copy(CCopied const &_Other) { CCopied Copy(_Other); (void)Copy; }
	struct CNotCopied // C
	{
		CNotCopied(DMibOwnActor CApp *_pThis) : m_pThis(_pThis) {}
		CNotCopied(CNotCopied const &) = delete;
		DMibOwnActor CApp *m_pThis;
	};

	// Misuses: each credits nothing.
	struct CMisuses
	{
		DMibOwnActor int m_Value; // W: not a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_Value' is declared to be the actor its function or object works for (DMibOwnActor), which on what isn't a pointer{{.*}}
		DMibOwnActor static CApp *ms_pApp; // W: a static data member
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'ms_pApp' is declared to be the actor its function or object works for (DMibOwnActor), which on a static data member{{.*}}
	};
	void fg_Later(CApp *_pThis);
	void fg_Later(DMibOwnActor CApp *_pThis); // W: only a later declaration
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_pThis' is declared to be the actor its function or object works for (DMibOwnActor), which on only a later declaration{{.*}}
	inline auto g_Lambda = [](DMibOwnActor CApp *_pThis) { (void)_pThis; }; // W: a lambda's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_pThis' is declared to be the actor its function or object works for (DMibOwnActor), which on a parameter of a lambda{{.*}}
	struct CBase { virtual void f_Work(CApp *_pApp); };
	struct CDerived : CBase { void f_Work(DMibOwnActor CApp *_pApp) override; }; // W: an override of an undeclared parameter
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_pApp' is declared to be the actor its function or object works for (DMibOwnActor), which on a parameter of a function that overrides{{.*}}
}
