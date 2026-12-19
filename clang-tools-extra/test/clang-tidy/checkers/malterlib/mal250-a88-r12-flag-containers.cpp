// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 88 (the twelfth review's d09b-flag-containers-entries.cpp, its marks: W must warn, C must stay clean; the decided verdicts of the
// coordinator's decisions on the review): every report pinned.
// run12.sh d09b-flag-containers-entries.cpp (d09 with an annotated collection in the unit): a flag holder in containers, bodiless accessors (T8's layout, R2's bodiless results)
#include "malterlib-actor-phase.h"
using namespace NMib;
using namespace NMib::NConcurrency;
namespace NF9
{
	struct CFlagged
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
	};
	template <typename T>
	struct TCLayoutVec
	{
		T *m_pData = nullptr;
		T &operator[](int _i);
		T &f_Inline(int _i) { return m_pData[_i]; }
	};
	template <typename T>
	struct TCOpt
	{
		T m_Value;
		T &f_Get();
	};
	void fg_Take(CFlagged &&_F);
	struct CEntry { int m_Value = 0; };
	struct CHolder
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> m_Items;
	};
	void fg_TakeH(CHolder &&_H);
	struct CApp : CPhaseActor
	{
		CFlagged *mp_pRaw = nullptr;
		TCOpt<CHolder> mp_OptH;
		TCLayoutVec<CHolder> mp_LayoutH;
		CHolder *mp_pRawH = nullptr;
		void f_V09() { fg_Take(fg_Move(*mp_pRaw)); } // W: through a pointer member
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_V10() { delete mp_pRaw; } // W: ended through a pointer member
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
		void f_V11() { mp_OptH.f_Get().m_Items.f_Clear(); } // W: a bodiless accessor's result (and generic, R4)
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_V12() { fg_TakeH(fg_Move(mp_OptH.f_Get())); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_V13() { fg_TakeH(fg_Move(mp_LayoutH[0])); } // W: a bodiless accessor of a holder by its layout (and generic)
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_V14() { fg_TakeH(fg_Move(*mp_pRawH)); } // W: moved out through a raw pointer member
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		void f_V15() { mp_LayoutH.f_Inline(0).m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		TCLayoutVec<CFlagged> mp_Layout;
		TCVector<CFlagged> mp_Listed;
		TCMap<int, CFlagged> mp_Map;
		TCOpt<CFlagged> mp_Opt;
		void f_V01() { fg_Take(fg_Move(mp_Layout[0])); } // W: a bodiless accessor of a holder by its layout (R2's bodiless result)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_V02() { fg_Take(fg_Move(mp_Layout.f_Inline(0))); } // W: an accessor with a body
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_V03() { fg_Take(fg_Move(mp_Listed[0])); } // W: an element of a listed buffer owner
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_V04() { fg_Take(fg_Move(*mp_Map.f_FindEqual(1))); } // W: an entry of a listed map
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_V05() { fg_Take(fg_Move(mp_Map[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_V06() { fg_Take(fg_Move(mp_Opt.f_Get())); } // W: a bodiless accessor of a holder by value
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_V07() { fg_Take(fg_Move(mp_Opt.m_Value)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_V08() { for (auto &Each : mp_Map) fg_Take(fg_Move(Each)); } // W: a range-for element
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
	};
}
