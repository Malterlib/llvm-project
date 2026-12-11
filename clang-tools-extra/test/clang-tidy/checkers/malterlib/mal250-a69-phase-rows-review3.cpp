// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 69 (the phase rows; the third code review's findings, each at its general fact). W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CState
{
	DMibActorEntries(Destroy) CMap m_Items;
};

// A4: generic code given the whole actor is exempt only for what it does to the whole object; a use of one of the
// actor's annotated members is judged in the body like in any function.
namespace NA4
{
	template <typename t_CApp> void fg_ClearItems(t_CApp &_App) { _App.mp_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
	template <typename t_CApp> void fg_FindItems(t_CApp &_App) { (void)_App.mp_Items.f_FindEqual(1); } // C
	template <typename t_CApp> void fg_Destroy(t_CApp *_pApp) { _pApp->~t_CApp(); } // C (the whole actor: the stated limit)
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		void f_G1() { fg_ClearItems(*this); } // C here (reported in the body)
		void f_G2() { fg_FindItems(*this); } // C
		void f_G3() { fg_Destroy(this); } // C (the stated limit)
	};
}
