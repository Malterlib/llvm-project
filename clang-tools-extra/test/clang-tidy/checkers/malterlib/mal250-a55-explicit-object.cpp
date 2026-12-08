// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 55 item 2 (the second audit of the phase rule, F2): the object of a member function with an explicit
// object parameter is that parameter, in the one place that says what the object of a body is (bodyObjectOf): the
// proof that a call is harmless walks its uses, callsOwnMethod follows the calls on it, and DMibRemovesNoEntries on
// such a function is verified like on any other (not the "called on no object" misuse). The audit's cases U24 to U27
// and M01 (a collection derived from a container, the implicit object twin M02).

#include "malterlib-actor-phase.h"

namespace NExplicitObject
{
	struct CEntry { int m_V = 0; };
	using CMap = TCMap<CStr, CEntry>;

	struct CColl
	{
		CMap m_Map;
		int m_nCount = 0;

		void f_Prune() { m_Map.f_Clear(); }
		template <typename tf_CThis>
		void f_ExplicitPrune(this tf_CThis &&_This) { _This.m_Map.f_Clear(); }
		void f_ExplicitPrune2(this CColl &_This) { _This.m_Map.f_Clear(); }
		void f_ExplicitPrune3(this CColl &_This) { _This.f_Prune(); }
		void f_ExplicitIterator(this CColl &_This) { for (auto It = _This.m_Map.f_GetIterator(); It;) It.f_Remove(); }
		DMibRemovesNoEntries void f_ExplicitDeclared(this CColl &_This) { _This.m_Map.f_Clear(); } // W: its body removes
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'f_ExplicitDeclared' is declared to remove no entry of its object and to give no non-const view of it away (DMibRemovesNoEntries), but its body removes from it{{.*}}
		DMibRemovesNoEntries void f_ExplicitDeclaredOk(this CColl &_This) { ++_This.m_nCount; (void)_This.m_Map["a"]; } // C: verified
		void f_ExplicitCount(this CColl &_This) { ++_This.m_nCount; } // C: its own value
		void f_ExplicitCopy(this CColl _This) { _This.m_Map.f_Clear(); } // C: of a copy of its own
	};

	// A collection derived from a container: its own member functions are proven from their bodies.
	struct CMyMap : CMap
	{
		void f_Expire(this CMyMap &_Self) { for (auto It = _Self.f_GetIterator(); It;) It.f_Remove(); }
		void f_ExpireImplicit() { for (auto It = f_GetIterator(); It;) It.f_Remove(); }
		void f_Touch(this CMyMap &_Self) { (void)_Self.f_FindEqual("a"); }
	};

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) CColl mp_Coll;
		DMibActorEntries(Destroy) CMyMap mp_MyMap;

		void f_U24() { mp_Coll.f_ExplicitPrune(); } // W: deduced explicit object removes from a part
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is declared to lose entries only in Destroy, but is changed here in 'f_U24'{{.*}}
		void f_U25() { mp_Coll.f_ExplicitPrune2(); } // W: typed explicit object removes from a part
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is declared to lose entries only in Destroy, but is changed here in 'f_U25'{{.*}}
		void f_U26() { mp_Coll.f_ExplicitPrune3(); } // W: explicit object calls a removing helper on it
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Coll' is declared to lose entries only in Destroy, but is changed here in 'f_U26'{{.*}}
		void f_U26b() { mp_Coll.f_ExplicitIterator(); } // W: an iterator of its part removes
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Coll' is declared to lose entries only in Destroy, but is changed here in 'f_U26b'{{.*}}
		void f_U27() { mp_Coll.f_ExplicitDeclared(); } // C here: declared, its false declaration reported at its body
		void f_U27b() { mp_Coll.f_ExplicitDeclaredOk(); } // C
		void f_U27c() { mp_Coll.f_ExplicitCount(); } // C
		void f_U27d() { mp_Coll.f_ExplicitCopy(); } // C: the call copies it
		void f_M01() { mp_MyMap.f_Expire(); } // W: explicit object removes through an iterator
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_MyMap' is declared to lose entries only in Destroy, but is changed here in 'f_M01'{{.*}}
		void f_M02() { mp_MyMap.f_ExpireImplicit(); } // W: the implicit object twin
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_MyMap' is declared to lose entries only in Destroy, but is changed here in 'f_M02'{{.*}}
		void f_M04() { mp_MyMap.f_Touch(); } // C: a lookup of the container it is
	};
}
