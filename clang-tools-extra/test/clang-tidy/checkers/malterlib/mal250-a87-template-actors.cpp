// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A member function of a class template's instantiation is the class's own code for the members the class (or its
// bases) declares, also of a type that depends on the template's parameters: judged in each instantiation as a
// non-template class's member function (one report per location and member). Explicitly and implicitly
// instantiated, partially specialized, a member function template, a dependent base declaring the member; in a
// function of the phases clean. Lines marked W must warn, C must stay clean.

#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;

namespace NA87Templates
{
	template <typename t_CType>
	struct TCExplicit : CActor
	{
		void f_Drop() { m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_DropInPhase() { m_Items.f_Clear(); } // C
		DMibActorEntries(Destroy) TCMap<int, t_CType> m_Items;
	};
	template struct TCExplicit<int>;

	template <typename t_CType>
	struct TCImplicit : CActor
	{
		DMibActorEntries(Destroy) TCMap<int, t_CType> m_Items;
		void f_Drop();
		template <typename t_CKey>
		void f_Remove(t_CKey const &_Key) { m_Items.f_Remove(_Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	};
	template <typename t_CType>
	void TCImplicit<t_CType>::f_Drop() { m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)

	template <typename t_CKey, typename t_CValue>
	struct TCPartial : CActor
	{
		DMibActorEntries(Destroy) TCMap<t_CKey, t_CValue> m_Items;
	};
	template <typename t_CValue>
	struct TCPartial<int, t_CValue> : CActor
	{
		DMibActorEntries(Destroy) TCMap<int, t_CValue> m_Items;
		void f_Drop() { m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	};

	template <typename t_CType>
	struct TCBase : CActor
	{
		DMibActorEntries(Destroy) TCMap<int, t_CType> m_Items;
	};
	template <typename t_CType>
	struct TCDerived : TCBase<t_CType>
	{
		void f_Drop() { this->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	};

	void fg_Use(TCImplicit<long> &_Implicit, TCPartial<int, long> &_Partial, TCDerived<long> &_Derived)
	{
		_Implicit.f_Drop();
		_Implicit.f_Remove(1);
		_Partial.f_Drop();
		_Derived.f_Drop();
	}
	// A second instantiation: one report per location and member.
	void fg_UseAgain(TCImplicit<short> &_Implicit) { _Implicit.f_Drop(); }
}
