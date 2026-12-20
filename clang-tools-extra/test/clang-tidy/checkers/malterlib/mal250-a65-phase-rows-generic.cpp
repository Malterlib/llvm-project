// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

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
	t_CValue &f_Emplace() { if (m_bValid) m_Value.~t_CValue(); new (&m_Value) t_CValue(); m_bValid = true; return m_Value; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended here, in 'f_Emplace', which isn't declared to end or replace what it holds (DMibReplacesHeldValue, a name of holderReplacingNames, or a removing declaration of a container), so its callers can't be judged; declare it (names rule N2)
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
void fg_ResetRef(TCRef<t_CValue> &_Ref) { *_Ref.m_pValue = t_CValue{}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
template <typename t_CValue>
void fg_ResetPointer(t_CValue **_ppValue) { **_ppValue = t_CValue{}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
template <typename t_CValue>
void fg_Read(t_CValue const &_Value) { (void)_Value; }
namespace std::ranges
{
	struct CDestroyAt
	{
		template <class t_CType>
		void operator()(t_CType *_pValue) const { _pValue->~t_CType(); } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own object (names rule N2)
	};
	inline constexpr CDestroyAt destroy_at{};
}
struct CReset
{
	template <class t_CType>
	void operator()(t_CType &_Value) const { _Value = t_CType{}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
};
inline constexpr CReset g_Reset{};
// A holder class template: its own member functions judge themselves.
template <typename t_CKey>
struct TCKeyedState
{
	DMibActorEntries(Destroy) TCMap<t_CKey, int> m_Items;
	void f_Reset() { *this = TCKeyedState{}; } // C [switch R3 D7]
};

struct CApp : CPhaseActor
{
	TCMyOptional<CState> mp_Optional;
	TCBox<CState> mp_Box;
	CState mp_State;
	TCKeyedState<int> mp_Keyed;

	void f_G1() { mp_Optional.f_Emplace(); } // C: a class template's member function given its object [switch R1: a holder handed on keeps its annotation]
	void f_G2() { mp_Box.f_Reset(); } // W [impl80: the coordinator's decision, a replacement judged at the call by declaration (holderReplacingNames), its body not read]
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Reset' here without the authority of those phases on its own object (names rule N2)
	void f_G3() { TCRef<CState> Ref{&mp_State}; fg_ResetRef(Ref); } // C: through an aggregate holding a pointer (and the holder's address kept in the aggregate, Assignment 67 A2) [switch R1: a holder handed on keeps its annotation]
	void f_G4() { CState *pState = &mp_State; fg_ResetPointer(&pState); } // C: through a pointer to a pointer (and the holder's address kept in a local whose address is given, Assignment 67 A2) [switch R1: a holder handed on keeps its annotation]
	void f_G5() { std::ranges::destroy_at(&mp_State); } // C: a function object's call operator [switch R1: a holder handed on keeps its annotation]
	void f_G6() { g_Reset(mp_State); } // C [switch R1: a holder handed on keeps its annotation]
	void f_G7() { auto fReset = [](auto &_Value) { _Value = {}; }; fReset(mp_State); } // W: a generic lambda held in a local
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	void f_G8() { fg_Read(mp_State); } // C: a const view
	void f_G9() { mp_Keyed.f_Reset(); } // W: a holder's own replacing function (holderReplacingNames) is judged at the call, its body free [impl88 LB1 / D18; C before]
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Reset' here without the authority of those phases on its own object (names rule N2)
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
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	void f_T2() { mp_fLater = [this] { mp_State = t_CState{}; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
};
template struct TCApp<CState>;
