// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A virtual call is judged by the declaration of the function the call names, whatever the object's class; a covariant result
// is judged as the named function's. An override that writes the declaration says the same as what it overrides.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CStateMore : CState { int m_More = 0; };
struct CName { int m_n = 0; };
struct CNameMore : CName { int m_More = 0; };
inline constexpr CNameMore gc_Name{};
void fg_Need(DMibStaticStorage CName const *_p);
struct CNames
{
	DMibStaticStorage virtual CName const *f_Static() const;
	virtual CName const *f_Plain() const;
};
struct CNamesMore : CNames
{
	DMibStaticStorage CNameMore const *f_Static() const override { return &gc_Name; } // C [1.2.4] the covariant result is declared as the named one
	CNameMore const *f_Plain() const override { return &gc_Name; } // C [1.2.4]
};
void f_StaticBase(CNames const &_Names) { fg_Need(_Names.f_Static()); } // C [1.2.4] by the function named
void f_StaticDerived(CNamesMore const &_Names) { fg_Need(_Names.f_Static()); } // C [1.2.4] the covariant result
void f_PlainBase(CNames const &_Names) { fg_Need(_Names.f_Plain()); } // W [1.2.4] the function named declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void f_PlainObject() { CNamesMore Names; CNames &r = Names; fg_Need(r.f_Plain()); } // W [1.2.4] whatever the object's class
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void f_PlainDerived(CNamesMore const &_Names) { fg_Need(_Names.f_Plain()); } // W [1.2.4]
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
struct CApp : CPhaseActor
{
	CStateMore mp_State;
	DMibReturnsPart() virtual CState *f_State() { return &mp_State; }
	virtual CState *f_Undeclared() { return &mp_State; }
};
struct CAppMore : CApp
{
	DMibReturnsPart() CStateMore *f_State() override { return &mp_State; } // C [1.2.4]
	CStateMore *f_Undeclared() override { return &mp_State; } // C [1.2.4]
	DMibActorPhase(Destroy) void fp_Named() { f_State()->m_Items.f_Clear(); } // C [1.2.4] a part of the own object by the covariant function's declaration
	DMibActorPhase(Destroy) void fp_Base() { CApp::f_State()->m_Items.f_Clear(); } // C [1.2.4]
	DMibActorPhase(Destroy) void fp_Undeclared() { f_Undeclared()->m_Items.f_Clear(); } // W [1.2.4] any object
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
	void f_Outside() { f_State()->m_Items.f_Clear(); } // W [1.2.4] outside the phase
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
};
