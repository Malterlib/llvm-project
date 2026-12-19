// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 88 (the twelfth review's d04b-template-arguments.cpp, its marks: W must warn, C must stay clean; the decided verdicts of the
// coordinator's decisions on the review): every report pinned.
// run12.sh d04b-template-arguments.cpp: lambdas in template arguments (T14, "the lambda at line N"), a holder's own class
// giving itself to a template explicitly.
#include "malterlib-actor-phase.h"
using namespace NMib;
using namespace NMib::NConcurrency;
namespace NT
{
	struct CEntry
	{
		int m_Value = 0;
	};
	using CEntries = TCMap<int, CEntry>;
	template <typename T>
	void fg_Reset2(T &_Value) { _Value = {}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	struct CHolder
	{
		DMibActorEntries(Destroy) CEntries m_Items;
		void f_Self() { fg_Reset2<CHolder>(*this); } // C: the holder's own class gives itself to generic code [switch R1: a holder handed on keeps its annotation]
		void f_SelfDeduced() { fg_Reset2(*this); } // C [switch R1: a holder handed on keeps its annotation]
	};
	struct CApp;
	template <auto tf_fFunction>
	void fg_CallValue(CApp &_App) { tf_fFunction(_App); }
	template <typename tf_FFunction>
	void fg_CallType(CApp &_App) { tf_FFunction()(_App); }
	template <auto tf_fFunction>
	struct TCCaller
	{
		static void fs_Call(CApp &_App) { tf_fFunction(_App); }
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CEntries mp_Items;
		CEntries *mp_pKept = nullptr;
		void f_T01() { fg_CallValue<[](CApp &_A) { _A.mp_Items.f_Clear(); }>(*this); } // W: a lambda as a non-type template argument
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_T02() { fg_CallType<decltype([](CApp &_A) { _A.mp_Items.f_Clear(); })>(*this); } // W: a lambda's type as a template argument
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_T03() { TCCaller<[](CApp &_A) { _A.mp_pKept = &_A.mp_Items; }>::fs_Call(*this); } // W: kept, in a class template's argument
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'mp_pKept', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_T04() { fg_CallValue<[](CApp &_A) { (void)_A; }>(*this); } // C
		DMibActorPhase(Destroy) void f_T05() { fg_CallValue<[](CApp &_A) { _A.mp_Items.f_Clear(); }>(*this); } // C: a lambda made in Destroy
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_T06();
	};
	inline constexpr auto gc_fClear = [](CApp &_A) { _A.mp_Items.f_Clear(); }; // W: a lambda in a constexpr variable
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	inline void CApp::f_T06() { fg_CallValue<gc_fClear>(*this); } // C: reported in the lambda
}
