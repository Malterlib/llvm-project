// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-actor-dispatch-this %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 55 item 5 (the second audit, F5 and F6). F5: a member declared DMibOwnActor of an aggregate is verified
// in every way clang initializes an aggregate: braces, parentheses (C++20: `CAgg Agg(p)`, `CAgg(p)`, `new CAgg(p)`, a
// temporary given on), and the functions that construct with what they are given (`fg_Construct` deducing the class
// or naming it, `std::construct_at`), by the members after the bases. F6: a function whose parameter reaches a
// parameter or member declared DMibOwnActor isn't one that "only constructs with" the actor's object in
// malterlib-actor-dispatch-this: its callers must give the own actor, reported at the call, as for a function that
// uses the actor's data. The audit's cases A01-A06, O15, O18, S04, S05, S07.

#include "malterlib-actor-phase.h"

namespace std
{
	template <typename t_CType, typename ...tp_CArgs>
	t_CType *construct_at(t_CType *_pObject, tp_CArgs &&...p_Args) { return ::new ((void *)_pObject) t_CType(static_cast<tp_CArgs &&>(p_Args)...); }
}
void *operator new(unsigned long, void *_pPlace) noexcept;

namespace NMib
{
	// The model of Malterlib's construction helpers of mal250-a50-own-actor.cpp.
	template <typename tf_CObject, typename tf_CParam> tf_CObject *fg_ConstructObject(int _Allocator, tf_CParam &&p_Param)
	{
		return new tf_CObject(static_cast<tf_CParam &&>(p_Param));
	}
	template <typename t_CType, typename t_CParam> struct TCConstruct
	{
		t_CParam &m_Param;
		template <typename tf_CObject> tf_CObject *fp_Create() { return fg_ConstructObject<tf_CObject>(0, m_Param); }
	};
	template <typename tf_CParam> TCConstruct<void, tf_CParam> fg_Construct(tf_CParam &&p_Param) { return {p_Param}; }
	template <typename tf_CType, typename tf_CParam> TCConstruct<tf_CType, tf_CParam> fg_Construct(tf_CParam &&p_Param) { return {p_Param}; }
	template <typename t_CObject> struct TCUniquePointer
	{
		template <typename tf_CParam> TCUniquePointer(TCConstruct<void, tf_CParam> &&_Construct) : m_p(_Construct.template fp_Create<t_CObject>()) {}
		t_CObject *m_p;
	};
}

namespace NOwnActorAggregate
{
	using namespace NMib::NConcurrency;
	struct CApp;
	struct CAgg // W: copied (assigned) by fs_MakeAgg below: the rule of a copy of an object with such a member
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored into it here may not be{{.*}}
	{
		DMibOwnActor CApp *m_pThis = nullptr;
		int m_Value = 0;
	};
	struct CHelper
	{
		CHelper(DMibOwnActor CApp *_pThis) : m_pThis(_pThis) {}
		DMibOwnActor CApp *m_pThis = nullptr;
	};
	void fg_Keep(CAgg const &_Agg);

	struct CApp : CActor
	{
		CApp *mp_pOther = nullptr;
		int mp_Value = 0;
		alignas(CAgg) unsigned char mp_Storage[sizeof(CAgg)];

		void f_A01() { CAgg Agg(mp_pOther); (void)Agg; } // W: parentheses, another actor
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored into it here may not be{{.*}}
		void f_A04() { CAgg Agg = CAgg(mp_pOther); (void)Agg; } // W: a functional cast
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored into it here may not be{{.*}}
		void f_A05() { std::construct_at(reinterpret_cast<CAgg *>(mp_Storage), mp_pOther); } // W: std::construct_at
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored into it here may not be{{.*}}
		void f_A06() { fg_Keep(CAgg(mp_pOther)); } // W: a temporary given on
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored into it here may not be{{.*}}
		void f_O18() { delete new CAgg(mp_pOther); } // W: new, parentheses
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored into it here may not be{{.*}}
		void f_A07() { CAgg Agg{mp_pOther}; (void)Agg; } // W: braces, as before
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored into it here may not be{{.*}}
		void f_A02() { NMib::TCUniquePointer<CAgg> pAgg(NMib::fg_Construct(mp_pOther)); (void)pAgg; } // W: fg_Construct deducing the aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored into it here may not be{{.*}}
		void f_A03() { (void)NMib::fg_Construct<CAgg>(mp_pOther); } // W: fg_Construct naming the aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_pThis' is declared to point to the actor its object works for (DMibOwnActor), but what is stored into it here may not be{{.*}}
		void f_A03c() { NMib::TCUniquePointer<CAgg> pAgg(NMib::fg_Construct(this)); (void)pAgg; } // C
		void f_A08() { CAgg Agg(this, 1); (void)Agg; } // C: parentheses with this
		void f_A09() { std::construct_at(reinterpret_cast<CAgg *>(mp_Storage), this); } // C
		void f_A10() { delete new CAgg(nullptr); } // C: null

		static CHelper *fs_NewHelper(CApp *_pApp) { return new CHelper(_pApp); }
		void f_S04() { delete fs_NewHelper(mp_pOther); } // W: a static function that constructs a helper with what it is given
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'fs_NewHelper' is given the object of an actor, which it uses like 'this' on the actor the call runs on, but this may be of another actor{{.*}}
		void f_S04c() { delete fs_NewHelper(this); } // C: given this
		static void fs_MakeAgg(CApp *_pApp, CAgg &o_Agg) { o_Agg = CAgg{_pApp}; }
		void f_S05() { CAgg Agg; fs_MakeAgg(mp_pOther, Agg); } // W: stores it into an aggregate's declared member
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'fs_MakeAgg' is given the object of an actor, which it uses like 'this' on the actor the call runs on, but this may be of another actor{{.*}}
		static void fs_Count(CApp *_pApp, int &o_Count) { o_Count = _pApp != nullptr; }
		void f_S08() { int Count = 0; fs_Count(mp_pOther, Count); } // C: only compares it
	};
	CHelper *fg_NewHelperFree(CApp *_pApp) { return new CHelper(_pApp); }
	void fg_CallFree(CApp *_pOther) { delete fg_NewHelperFree(_pOther); } // C here: a free function's parameter, its callers checked
	struct CCaller : CActor
	{
		CApp *mp_pOther = nullptr;
		void f_S07() { fg_CallFree(mp_pOther); } // W: given another actor, through two free functions that construct with it
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'fg_CallFree' is given the object of an actor{{.*}}
	};
}
