// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// D18: a member function of a class template whose body ends or replaces a holder that is the class's own storage (reached
// from `this` through the class's own members, by value) must be DECLARED so: DMibReplacesHeldValue, a name of
// holderReplacingNames, or a declaration or name of a container that changes its elements. Declared: its body is free
// and every call is a holder event judged at the call (outside the phases W, in them C). Not declared: the body is
// reported at its FIRST such operation, with the wording to declare it. A constructor, a destructor and an assignment are
// judged as before; a function with no body in the unit isn't reported here; what a raw pointer member points to is any
// object (D5): a holder ended through it needs authority as before. W: reported, C: clean.
#include "malterlib-actor-phase.h"
void *operator new(decltype(sizeof(0)), void *_p) noexcept;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CH
{
	DMibActorEntries(Destroy) CMap m_M;
};
template <typename t_CValue>
struct TCUndeclared
{
	union { t_CValue m_Value; };
	bool m_bValid = false;
	TCUndeclared() {}
	~TCUndeclared() {}
	t_CValue &f_Emplace()
	{
		if (m_bValid)
			m_Value.~t_CValue(); // W: the first operation of an undeclared function: declare it
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is ended here, in 'f_Emplace', which isn't declared to end or replace what it holds (DMibReplacesHeldValue, a name of holderReplacingNames, or a removing declaration of a container), so its callers can't be judged; declare it (names rule N2)
		new (&m_Value) t_CValue(); // C: the same function, reported once
		m_bValid = true;
		return m_Value;
	}
	void f_Bodiless();
};
template <typename t_CValue>
struct TCDeclared
{
	t_CValue m_Value;
	DMibReplacesHeldValue void f_Renew() { m_Value = t_CValue{}; } // C: declared: its body is free
	void f_Reset() { m_Value = t_CValue{}; } // C: a name of holderReplacingNames: declared
};
template <typename t_CValue>
struct TCThroughPointer
{
	t_CValue *m_pValue = nullptr;
	void f_Drop() { *m_pValue = t_CValue{}; } // W: through a raw pointer member: any object, as before
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here, in 'f_Drop', which isn't declared to end or replace what it holds (DMibReplacesHeldValue, a name of holderReplacingNames, or a removing declaration of a container), so its callers can't be judged; declare it (names rule N2)
};
struct CApp : NMib::NConcurrency::CActor
{
	TCUndeclared<CH> mp_Undeclared;
	TCDeclared<CH> mp_Declared;
	TCThroughPointer<CH> mp_Through;

	void f_Undeclared() { (void)mp_Undeclared.f_Emplace(); } // C: judged in its body
	void f_Bodiless() { mp_Undeclared.f_Bodiless(); } // C: the definition's unit reports it
	void f_Through() { mp_Through.f_Drop(); } // C: the report is in the body
	void f_Renew() { mp_Declared.f_Renew(); } // W: declared, judged at the call
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Renew' here without the authority of those phases on its own object (names rule N2)
	void f_Reset() { mp_Declared.f_Reset(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Reset' here without the authority of those phases on its own object (names rule N2)
	DMibActorPhase(Destroy) void fp_InPhase()
	{
		mp_Declared.f_Renew(); // C
		mp_Declared.f_Reset(); // C
		(void)mp_Undeclared.f_Emplace(); // C
	}
};
