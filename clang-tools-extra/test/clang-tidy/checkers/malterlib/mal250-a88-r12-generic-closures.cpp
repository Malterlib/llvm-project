// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 88 (the twelfth review's d10b-generic-closures-one.cpp, its marks: W must warn, C must stay clean; the decided verdicts of the
// coordinator's decisions on the review): every report pinned.
// run12.sh d10b-generic-closures-one.cpp (d10 without the int instantiation): closures written in a template's instantiation made of a holder class, reaching
// the holder through a capture of a type that doesn't depend on the template's parameters (T14: "What it reaches along
// that type's own structure ... is reached generically"; R4: "a parameter of a type that doesn't depend on the
// template's parameters" is judged in the body).
#include "malterlib-actor-phase.h"
using namespace NMib;
using namespace NMib::NConcurrency;
namespace NGC
{
	struct CEntry
	{
		int m_Value = 0;
	};
	struct CHolder
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> m_Items;
	};
	struct CApp;
	extern NFunction::TCFunction<void ()> g_fLater;
	template <typename T>
	struct TCHelper
	{
		static void fs_Kept(CApp *_pApp);
		static void fs_InPlace(CApp *_pApp);
		static void fs_Actor(CApp *_pApp);
		static void fs_Direct(CApp *_pApp);
		static void fs_KeptRef(CApp &_App);
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
		CHolder mp_Holder;
		void f_C01() { TCHelper<CHolder>::fs_Kept(this); } // C: nothing generic given
		void f_C02() { TCHelper<CHolder>::fs_InPlace(this); } // C
		void f_C03() { TCHelper<CHolder>::fs_Actor(this); } // C
		void f_C04() { TCHelper<CHolder>::fs_Direct(this); } // C
		void f_C05() { TCHelper<CHolder>::fs_KeptRef(*this); } // C
		void f_C06() {} // C
	};
	template <typename T>
	void TCHelper<T>::fs_Kept(CApp *_pApp) { g_fLater = [_pApp] { _pApp->mp_Holder = {}; }; } // W: a capture of a type that doesn't depend on T
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	template <typename T>
	void TCHelper<T>::fs_InPlace(CApp *_pApp) { [_pApp] { _pApp->mp_Holder.m_Items.f_Clear(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	template <typename T>
	void TCHelper<T>::fs_Actor(CApp *_pApp) { g_fLater = [_pApp] { _pApp->mp_Items.f_Clear(); }; } // W: the actor's own member
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	template <typename T>
	void TCHelper<T>::fs_Direct(CApp *_pApp) { _pApp->mp_Holder = {}; } // W: the same without a closure
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	template <typename T>
	void TCHelper<T>::fs_KeptRef(CApp &_App) { g_fLater = [&_App] { _App.mp_Holder.m_Items.f_Clear(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
}
