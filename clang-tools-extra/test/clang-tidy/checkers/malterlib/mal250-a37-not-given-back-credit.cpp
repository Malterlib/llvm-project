// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 37, item 3 (CONTRACTS.md §2.3 "Usability on real actors", the credit of P1c): the entries rule's argument
// test of a lookup (memberGives, givesOf: lookupArgumentGivesBack) skips an argument bound to a parameter declared
// DMibNotGivenBack: by the callee's verified declaration the result is never that argument nor what is reached through
// it, and it isn't kept. The wrong neighbours stay refused: the same lookup not declared (W1), another argument of the
// same call that can give back (W2), another object's map (W3), and an insert, whose element test is unchanged (W4).
// The new engine only; the old engine has no such credit (it reports C1, C2, C4 as before).
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
namespace NCredit
{
	struct CE { int m_V = 0; };
	struct CDesc { int const *m_pColumns = nullptr; };   // a pointer key's pointee: not plain, unrelated to CE
	struct CHint { CE *m_pEntry = nullptr; };            // holds a pointer to the element type
	template <typename t_CKey, typename t_CValue>
	struct TCKeyed
	{
		using value_type = t_CValue;
		struct CNode { t_CKey m_Key; t_CValue m_Value; CNode *m_pNext = nullptr; };
		template <typename tf_CKey>
		t_CValue *f_FindEqual(DMibNotGivenBack tf_CKey &&_Key)
		{
			for (CNode *pNode = mp_pFirst; pNode; pNode = pNode->m_pNext)
				if (pNode->m_Key == _Key)
					return &pNode->m_Value;
			return nullptr;
		}
		template <typename tf_CKey>
		t_CValue *f_FindUndeclared(tf_CKey &&_Key) { return fg_ModelResult<t_CValue *>(*this); }                                   // the same lookup, not declared
		t_CValue *f_FindNear(DMibNotGivenBack t_CKey const &_Key, CHint const &_Near) { return fg_ModelResult<t_CValue *>(*this); } // a second argument not declared
		t_CValue *f_FindTwo(DMibNotGivenBack t_CKey const &_Key, DMibNotGivenBack CHint const &_Near) { return fg_ModelResult<t_CValue *>(*this); }
		void f_Insert(DMibNotGivenBack t_CKey const &_Key, t_CValue _Value);          // an insert: the element test
		CNode *mp_pFirst = nullptr;
	};
	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCKeyed<CDesc const *, CE> mp_ByDesc;
		DMibActorEntriesOf(mp_ByDesc) CE *mp_pDesc = nullptr;
		DMibActorEntriesOf(mp_ByDesc) TCKeyed<CDesc const *, CE *> mp_Index; // holds pointers to entries of mp_ByDesc
		CE m_Foreign;
		// The credit: a key bound to a parameter declared so can't be given back.
		void f_C1(CDesc const *_pDesc) { mp_pDesc = mp_ByDesc.f_FindEqual(_pDesc); }                   // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:47: warning: 'mp_pDesc' is declared to point to an entry of 'mp_ByDesc' (DMibActorEntriesOf), but what is given t{{.*}}
		void f_C2(CDesc const *_pDesc) { if (auto *p = mp_ByDesc.f_FindEqual(_pDesc)) mp_pDesc = p; }  // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:92: warning: 'mp_pDesc' is declared to point to an entry of 'mp_ByDesc' (DMibActorEntriesOf), but what is given t{{.*}}
		CE &f_C3(CDesc const *_pDesc) { return *mp_ByDesc.f_FindEqual(_pDesc); }                       // C (not annotated: nothing judged)
		void f_C4(CDesc const *_pDesc, CHint const &_Hint) { mp_pDesc = mp_ByDesc.f_FindTwo(_pDesc, _Hint); } // C: both declared
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:67: warning: 'mp_pDesc' is declared to point to an entry of 'mp_ByDesc' (DMibActorEntriesOf), but what is given t{{.*}}
		// Wrong neighbours: still refused.
		void f_W1(CDesc const *_pDesc) { mp_pDesc = mp_ByDesc.f_FindUndeclared(_pDesc); }               // W: the callee's parameter not declared
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'mp_pDesc' is declared to point to an entry of 'mp_ByDesc' (DMibActorEntriesOf), but what is given t{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:47: warning: 'mp_pDesc' is declared to point to an entry of 'mp_ByDesc' (DMibActorEntriesOf), but what is given t{{.*}}
		void f_W2(CDesc const *_pDesc, CHint const &_Hint) { mp_pDesc = mp_ByDesc.f_FindNear(_pDesc, _Hint); } // W: another argument can give back
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:67: warning: 'mp_pDesc' is declared to point to an entry of 'mp_ByDesc' (DMibActorEntriesOf), but what is given t{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:67: warning: 'mp_pDesc' is declared to point to an entry of 'mp_ByDesc' (DMibActorEntriesOf), but what is given t{{.*}}
		void f_W3(CApp &_Other, CDesc const *_pDesc) { mp_pDesc = _Other.mp_ByDesc.f_FindEqual(_pDesc); } // W: another object's map
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:61: warning: 'mp_pDesc' is declared to point to an entry of 'mp_ByDesc' (DMibActorEntriesOf), but what is given t{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:61: warning: 'mp_pDesc' is declared to point to an entry of 'mp_ByDesc' (DMibActorEntriesOf), but what is given t{{.*}}
		void f_W4(CDesc const *_pDesc) { mp_Index.f_Insert(_pDesc, &m_Foreign); }                       // W: an insert of a foreign element
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'mp_Index' is declared to hold entries of 'mp_ByDesc' (DMibActorEntriesOf), but what is given to it {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:62: warning: 'mp_Index' is declared to hold entries of 'mp_ByDesc' (DMibActorEntriesOf), but what is given to it {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:54: warning: 'mp_Index' is declared to hold entries of 'mp_ByDesc' (DMibActorEntriesOf), but what is given to it {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:62: warning: 'mp_Index' is declared to hold entries of 'mp_ByDesc' (DMibActorEntriesOf), but what is given to it {{.*}}
		void f_C5(CDesc const *_pDesc) { mp_Index.f_Insert(_pDesc, mp_pDesc); }                         // C, reported by the letter as before: an insert's key is judged by the insert's own test (the credit is a lookup's)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'mp_Index' is declared to hold entries of 'mp_ByDesc' (DMibActorEntriesOf), but what is given to it {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:54: warning: 'mp_Index' is declared to hold entries of 'mp_ByDesc' (DMibActorEntriesOf), but what is given to it {{.*}}
	};
}
