// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-actor-dispatch-this %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 56 item 4 (the third audit of the phase rule, N6): a construction function of the standard library,
// `std::make_unique<T>(...)`, `std::make_shared<T>(...)`, a container's `emplace_back(...)`, constructs with what it is
// given in code of its own, as `fg_Construct` does: listed in ConstructionFunctions with how its class and the
// constructor's arguments are found, it is verified at the call, for a parameter and an aggregate's member declared
// DMibOwnActor (malterlib-actor-phase) and for a helper of an actor given an actor's object
// (malterlib-actor-dispatch-this), and the construction inside it is its own (not reported a second time). The
// audit's cases I17, I28, I29 and chain B's shape. Lines marked // W must warn, // C must stay clean.

#include "malterlib-actor-phase.h"

namespace std
{
	template <typename t_CType>
	struct unique_ptr
	{
		t_CType *m_p = nullptr;
	};
	template <typename t_CType>
	struct shared_ptr
	{
		t_CType *m_p = nullptr;
	};
	template <typename t_CType, typename ...tp_CArgs>
	unique_ptr<t_CType> make_unique(tp_CArgs &&...p_Args) { return {new t_CType(static_cast<tp_CArgs &&>(p_Args)...)}; }
	template <typename t_CType, typename ...tp_CArgs>
	shared_ptr<t_CType> make_shared(tp_CArgs &&...p_Args) { return {new t_CType(static_cast<tp_CArgs &&>(p_Args)...)}; }
	template <typename t_CType>
	struct vector
	{
		using value_type = t_CType;
		template <typename ...tp_CArgs>
		t_CType &emplace_back(tp_CArgs &&...p_Args) { return *new t_CType(static_cast<tp_CArgs &&>(p_Args)...); }
	};
}

namespace NConstructionFunctions
{
	using namespace NMib::NConcurrency;
	struct CApp;
	struct CHelper : CActorInternal
	{
		CHelper(DMibOwnActor CApp *_pThis, int _Value) : m_pThis(_pThis), m_Value(_Value) {}
		DMibOwnActor CApp *m_pThis = nullptr;
		int m_Value = 0;
	};
	struct CAgg
	{
		DMibOwnActor CApp *m_pThis = nullptr;
		int m_Value = 0;
	};

	struct CApp : CActor
	{
		CApp *mp_pOther = nullptr;
		std::vector<CHelper> mp_Helpers;

		void f_I29() { auto p = std::make_unique<CHelper>(mp_pOther, 1); (void)p; } // W: another actor's object
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'CHelper' is constructed with the object of an actor, which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: '_pThis' is declared to be the actor its function works for {{.*}}
		void f_I28() { auto p = std::make_unique<CAgg>(mp_pOther); (void)p; } // W: an aggregate's member
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_pThis' is declared to point to the actor its object works{{.*}}
		void f_I30() { auto p = std::make_shared<CHelper>(mp_pOther, 2); (void)p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'CHelper' is constructed with the object of an actor, which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: '_pThis' is declared to be the actor its function works for {{.*}}
		void f_I17() { mp_Helpers.emplace_back(mp_pOther, 3); } // W: the container's element
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'CHelper' is constructed with the object of an actor, which {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: '_pThis' is declared to be the actor its function works for {{.*}}
		void f_C01() { auto p = std::make_unique<CHelper>(this, 1); (void)p; } // C: the own object
		void f_C02() { mp_Helpers.emplace_back(this, 3); } // C
		void f_C03() { auto p = std::make_unique<CAgg>(nullptr); (void)p; } // C: null
	};
}
