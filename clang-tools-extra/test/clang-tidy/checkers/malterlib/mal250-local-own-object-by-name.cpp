// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// D22: a call whose object is the function's own object (`this`, explicit or implied) to a member function of the same class
// or a base of it, classified ONLY BY NAME (holderReplacingNames), is no holder event: the callee's body is judged where it
// is written, with its own phases (a removal from the class's own annotated member in a function named f_Reset without the
// phase is reported in that body). A callee DECLARED DMibReplacesHeldValue stays an event on `this` (the caller needs the
// authority of the phases); a member of another class is an event by its name as before. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using CMap = NMib::NContainer::TCMap<int, int>;
struct CInner
{
	DMibActorEntries(Destroy) CMap m_M;
	void f_Reset();
};
struct CApp : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CInner mp_Inner;
	void f_Reset() { mp_M.f_Clear(); } // W in the body: the removal outside the phases is reported where it is written
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibReplacesHeldValue void f_Renew() { mp_M.f_Clear(); } // W in the body too
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_CallImplied() { f_Reset(); } // C: by name on `this`
	void f_CallThis() { this->f_Reset(); } // C
	void f_CallDeref() { (*this).f_Reset(); } // C
	void f_CallDeclared() { f_Renew(); } // W: declared, the caller needs the authority
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Renew' here without the authority of those phases on its own object (names rule N2)
	void f_CallInner() { mp_Inner.f_Reset(); } // W: another class's, by its name
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Reset' here without the authority of those phases on its own object (names rule N2)
	DMibActorPhase(Destroy) void fp_InPhase()
	{
		f_Renew(); // C
		mp_Inner.f_Reset(); // C
	}
};
