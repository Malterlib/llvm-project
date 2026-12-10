// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 65 item 2: generic code by ONE predicate (genericFor). Code instantiated with a holder's class (a free
// function template, a class template's member function, a generic lambda's or a function object's call operator, a
// constructor), entered only by calls, doesn't judge its holder operations: each call of it given a changeable view of
// the holder at any depth is a hand-out at the call. Never the actor's own class's code or the holder's own class's,
// nor a closure in it: those judge themselves. W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
void *operator new(decltype(sizeof(0)), void *_p) noexcept;
struct CState
{
	DMibActorEntries(Destroy) CMap m_Items;
};
template <typename t_CValue>
struct TCMyOptional
{
	union { t_CValue m_Value; };
	bool m_bValid = false;
	TCMyOptional() {}
	~TCMyOptional() {}
	t_CValue &f_Emplace() { if (m_bValid) m_Value.~t_CValue(); new (&m_Value) t_CValue(); m_bValid = true; return m_Value; }
	t_CValue &operator * () { return m_Value; }
};
template <typename t_CValue>
struct TCBox
{
	t_CValue m_Value;
	void f_Reset() { m_Value = t_CValue{}; }
};
template <typename t_CValue>
struct TCRef
{
	t_CValue *m_pValue;
};
template <typename t_CValue>
void fg_ResetRef(TCRef<t_CValue> &_Ref) { *_Ref.m_pValue = t_CValue{}; }
template <typename t_CValue>
void fg_ResetPointer(t_CValue **_ppValue) { **_ppValue = t_CValue{}; }
template <typename t_CValue>
void fg_Read(t_CValue const &_Value) { (void)_Value; }
namespace std::ranges
{
	struct CDestroyAt
	{
		template <class t_CType>
		void operator()(t_CType *_pValue) const { _pValue->~t_CType(); }
	};
	inline constexpr CDestroyAt destroy_at{};
}
struct CReset
{
	template <class t_CType>
	void operator()(t_CType &_Value) const { _Value = t_CType{}; }
};
inline constexpr CReset g_Reset{};
// A holder class template: its own member functions judge themselves.
template <typename t_CKey>
struct TCKeyedState
{
	DMibActorEntries(Destroy) TCMap<t_CKey, int> m_Items;
	void f_Reset() { *this = TCKeyedState{}; }
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
};

struct CApp : CPhaseActor
{
	TCMyOptional<CState> mp_Optional;
	TCBox<CState> mp_Box;
	CState mp_State;
	TCKeyedState<int> mp_Keyed;

	void f_G1() { mp_Optional.f_Emplace(); } // W: a class template's member function given its object
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
	void f_G2() { mp_Box.f_Reset(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:16: warning: 'm_Items' is given away here where the check can't follow it{{.*}}
	void f_G3() { TCRef<CState> Ref{&mp_State}; fg_ResetRef(Ref); } // W: through an aggregate holding a pointer (and the holder's address kept in the aggregate, Assignment 67 A2)
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
	void f_G4() { CState *pState = &mp_State; fg_ResetPointer(&pState); } // W: through a pointer to a pointer (and the holder's address kept in a local whose address is given, Assignment 67 A2)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
	void f_G5() { std::ranges::destroy_at(&mp_State); } // W: a function object's call operator
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
	void f_G6() { g_Reset(mp_State); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
	void f_G7() { auto fReset = [](auto &_Value) { _Value = {}; }; fReset(mp_State); } // W: a generic lambda held in a local
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
	void f_G8() { fg_Read(mp_State); } // C: a const view
	void f_G9() { mp_Keyed.f_Reset(); } // C: reported in its own class's code
	DMibActorPhase(Destroy) void f_P1() { mp_Optional.f_Emplace(); g_Reset(mp_State); } // C: in its phase
};

// An actor class template: its own code, through a pointer and in a closure, judges itself.
template <typename t_CState>
struct TCApp : CPhaseActor
{
	t_CState mp_State;
	t_CState *mp_pState = &mp_State;
	TCFunction<void ()> mp_fLater;
	void f_T1() { *mp_pState = t_CState{}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
	void f_T2() { mp_fLater = [this] { mp_State = t_CState{}; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
};
template struct TCApp<CState>;
