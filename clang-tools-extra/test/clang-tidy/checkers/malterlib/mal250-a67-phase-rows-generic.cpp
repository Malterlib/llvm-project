// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 67 item 4 (the phase rows): generic code is exempt by how the holder entered it, a parameter (or the object)
// whose declared type depends on the template's parameters and is made of the holder's class (the second review's A3;
// C1: an actor given whole, only its holders' members at the call); a call of code that isn't known (through a pointer
// to a function or a member function, a virtual call) hands out the holders it is given, and a holder's address kept or
// returned is a hand-out as the collection's is (A2). W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using NMib::NFunction::TCFunction;
using CMap = TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CApp;
extern CApp *g_pApp;
struct CRegistry { CApp *m_pApp = nullptr; CState *m_pState = nullptr; };
template <typename t_CState> void fg_ResetGlobal();
template <typename t_CState> void fg_ResetVia(CRegistry &_Registry) { *_Registry.m_pState = t_CState{}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
template <typename t_CState> void fg_ResetActor(CRegistry &_Registry);
template <typename t_CValue> void fg_Reset(t_CValue &_Value) { _Value = t_CValue{}; } // C
template <typename t_CValue> void fg_ResetPointer(t_CValue *_pValue) { *_pValue = t_CValue{}; } // C
void fg_Plain(CState &_State) { (void)_State; } // C
struct CHandlerBase { virtual void f_On(CState &_State) = 0; };
template <typename t_CValue> struct TCHandler : CHandlerBase { void f_On(CState &_State) override { _State = t_CValue{}; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
struct CResetter { template <typename t_CValue> void f_Reset(t_CValue &_Value) { _Value = t_CValue{}; } };
template <typename t_CValue> struct TCOptional { t_CValue m_Value; void f_Reset() { m_Value = t_CValue{}; } }; // C
struct CApp : CPhaseActor
{
	CState mp_State;
	CRegistry mp_Registry;
	CHandlerBase *mp_pHandler = new TCHandler<CState>();
	CResetter mp_Resetter;
	TCOptional<CState> mp_Optional;
	CState *mp_pKept = nullptr;
	void f_G1() { fg_ResetGlobal<CState>(); } // C (reported in the body)
	void f_G2() { mp_Registry.m_pState = &mp_State; } // W (a holder's address kept)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is kept here in the member 'm_pState', through whi{{.*}}
	void f_G3() { fg_ResetVia<CState>(mp_Registry); } // C (reported in the body)
	void f_G4() { fg_ResetActor<CState>(mp_Registry); } // C (reported in the body)
	void f_P1() { void (*pReset)(CState &) = &fg_Reset<CState>; pReset(mp_State); } // W (resolved: the generic callee's caller side)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	void f_P2() { TCFunction<void (CState &)> fReset = &fg_Reset<CState>; fReset(mp_State); } // W (the model's call operator, its parameters the class template's own pack, has no body: a type-erased callable, code that isn't known (T13): given away, Assignment 80)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is given away here, to 'operator()', where the che{{.*}}
	void f_P3() { mp_pHandler->f_On(mp_State); } // W (virtual)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is given away here, to 'f_On', where the check can{{.*}}
	void f_P4() { auto pReset = &CResetter::f_Reset<CState>; (mp_Resetter.*pReset)(mp_State); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	void f_P5() { fg_Reset(mp_State); } // W (direct)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	void f_P6() { fg_ResetPointer(&mp_State); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	void f_P7(bool _b) { void (*pDo)(CState &) = _b ? &fg_Plain : &fg_Reset<CState>; pDo(mp_State); } // W (not one function)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is given away here, to 'pDo', where the check can'{{.*}}
	void f_P8() { void (*pDo)(CState &) = &fg_Plain; pDo(mp_State); } // C (resolved: a function with a body that changes nothing)
	void f_O1() { mp_Optional.f_Reset(); } // W (the object of a class template made with the holder; what it holds by value is a holder's, not a container's element: one report, Assignment 70)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	void f_K1() { mp_pKept = &mp_State; } // W (a holder's address kept, as the collection's)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is kept here in the member 'mp_pKept', through whi{{.*}}
	CState &fp_State() { return mp_State; } // W (returned changeable)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is returned here by non-const reference or pointer{{.*}}
	CState const &fp_StateConst() const { return mp_State; } // C
};
CApp *g_pApp = nullptr;
template <typename t_CState> void fg_ResetGlobal() { g_pApp->mp_State = t_CState{}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
template <typename t_CState> void fg_ResetActor(CRegistry &_Registry) { _Registry.m_pApp->mp_State = t_CState{}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}

// C1: an actor class template made with a holder class, given whole to generic code.
template <typename t_CApp> void fg_ResetState(t_CApp &_App) { _App.mp_State = {}; } // C
template <typename t_CApp> void fg_ClearMember(t_CApp &_App) { _App.mp_Items.f_Clear(); } // W (a use of the actor's annotated member: judged in the body, Assignment 69 A4)
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
template <typename t_CState>
struct TCApp : CPhaseActor
{
	t_CState mp_State;
	DMibActorEntries(Destroy) CMap mp_Items;
	void f_A1() { fg_ResetState(*this); } // W of m_Items only
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	void f_A3() { fg_ClearMember(*this); } // W of m_Items only
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
};
template struct TCApp<CState>;
