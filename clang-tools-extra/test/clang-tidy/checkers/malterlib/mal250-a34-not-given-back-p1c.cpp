// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 34 (the rest), item 2: the design's test (reviews/design-keyed-entries/tests/p1c-not-given-back.cpp, with
// the macro from the lit Inputs). This assignment builds the VERIFICATION only: f_FindHinted's false declaration is
// reported at its return (W2) by the new engine; the credit (the entries rule skipping an argument bound to a parameter
// declared so, which makes C1 to C3 clean) comes after the keyed-entries branch merges. Assignment 37 (the credit, built
// after the merge): the new engine no longer reports C1 and C2 (the pointer key bound to f_FindEqual's parameter declared
// so) nor f_W2's call (f_FindHinted's parameter is declared so: its false declaration is reported in its own body, W2,
// and the caller is credited, by the design); W1 and W3 as before; the old engine as before.
// P1c: DMibNotGivenBack on a key parameter: the function's result is never that argument, a part of it, nor what is reached
// through it, verified at each return of the annotated function's own body (every instantiation); a call's argument bound
// to such a parameter is skipped by the accessor test (argumentCanGiveBack / canGiveBack). Lit headers; the annotation is
// spelled here because neither the engine nor the framework has it yet (today the engine ignores it: C1-C3 are reported now).
// After P1c: C1-C3 clean; W1, W3 reported at the call as today; W2 reported at the return in f_FindHinted's body
// ("... may be that argument, a part of it, or what is reached through it ...") and its caller credited.
// Assignment 55 item 1: the model collection's f_FindEqual returns a pointer into a node it reaches through its pointer
// member, which the phase rule's proof (its own walk) can't follow: each call of it on an annotated collection is reported
// as given away (the lines pinned the old proof, which read a node pointer as a value).
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
namespace NP1c
{
	struct CE { int m_V = 0; };
	struct CDesc { int const *m_pColumns = nullptr; };          // a pointer key's pointee: not plain, unrelated to CE
	struct CHint { CE *m_pEntry = nullptr; };                   // holds a pointer to the element type
	template <typename t_CKey, typename t_CValue>
	struct TCKeyed
	{
		using value_type = t_CValue;
		struct CNode { t_CKey m_Key; t_CValue m_Value; CNode *m_pNext = nullptr; };
		template <typename tf_CKey>
		t_CValue *f_FindEqual(DMibNotGivenBack tf_CKey &&_Key)  // as TCMap::f_FindEqual would be declared
		{
			for (CNode *pNode = mp_pFirst; pNode; pNode = pNode->m_pNext)
				if (pNode->m_Key == _Key)
					return &pNode->m_Value;
			return nullptr;
		}
		t_CValue *f_FindHinted(DMibNotGivenBack CHint const &_Hint) { return _Hint.m_pEntry; } // a false declaration: W2
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:72: warning: 'f_FindHinted' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it re{{.*}}
		t_CValue *f_FindByHint(CHint const &_Hint) { return fg_ModelResult<t_CValue *>(*this); }             // not declared so: judged by the type of the argument
		CNode *mp_pFirst = nullptr;
	};
	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCKeyed<CDesc const *, CE> mp_ByDesc;
		DMibActorEntries(Destroy) TCKeyed<int, CE> mp_ById;
		DMibActorEntriesOf(mp_ByDesc) CE *mp_pDesc = nullptr;
		DMibActorEntriesOf(mp_ById) CE *mp_pId = nullptr;
		void f_C1(CDesc const *_pDesc) { mp_pDesc = mp_ByDesc.f_FindEqual(_pDesc); }       // C: a pointer key (the SQLite backend's shape)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'mp_ByDesc' is given away here, to 'f_FindEqual{{.*}}
		void f_C2(CDesc const *_pDesc) { if (auto *p = mp_ByDesc.f_FindEqual(_pDesc)) mp_pDesc = p; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:50: warning: 'mp_ByDesc' is given away here, to 'f_FindEqual{{.*}}
		void f_C3(CHint const &_Hint) { mp_pId = mp_ById.f_FindEqual(_Hint.m_pEntry->m_V); } // C: a key computed from what holds an element pointer
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'mp_ById' is given away here, to 'f_FindEqual{{.*}}
		void f_W1(CHint const &_Hint) { mp_pId = mp_ById.f_FindByHint(_Hint); }            // W: an undeclared parameter given what can give back
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'mp_pId' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but what is given to it{{.*}}
		void f_W2(CHint const &_Hint) { mp_pId = mp_ById.f_FindHinted(_Hint); }            // W: reported in f_FindHinted at its return
		void f_W3(CApp &_Other, CDesc const *_pDesc) { mp_pDesc = _Other.mp_ByDesc.f_FindEqual(_pDesc); } // W: another object's map
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:61: warning: 'mp_ByDesc' is given away here, to 'f_FindEqual{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:61: warning: 'mp_pDesc' is declared to point to an entry of 'mp_ByDesc' (DMibActorEntriesOf), but what is given t{{.*}}
	};
}
