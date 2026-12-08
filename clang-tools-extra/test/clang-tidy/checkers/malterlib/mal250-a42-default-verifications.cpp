// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=PHASE %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=CALL %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 42, fix list 13 item 1: DMibNotGivenBack (malterlib-actor-phase) and DMibRunsGivenFunctionInPlace
// (malterlib-coroutine-lambda-call) are verified by default (no engine option), as their credit in the entries rule
// (a default) is given by default: a false declaration is reported in the annotated body, and the call site of a true
// one is credited. // W wrong, // C correct code.
// Assignment 55 item 1: the model collection's f_FindEqual returns a pointer into a node it reaches through its pointer
// member, which the phase rule's proof (its own walk) can't follow: each call of it on an annotated collection is reported
// as given away (the lines pinned the old proof, which read a node pointer as a value).
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#include "malterlib-runs-in-place.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
namespace NDefaultNotGivenBack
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
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:72: warning: 'f_FindHinted' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but {{.*}}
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
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:47: warning: 'mp_ByDesc' is given away here, to 'f_FindEqual{{.*}}
		void f_C2(CDesc const *_pDesc) { if (auto *p = mp_ByDesc.f_FindEqual(_pDesc)) mp_pDesc = p; }
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:50: warning: 'mp_ByDesc' is given away here, to 'f_FindEqual{{.*}}
		void f_C3(CHint const &_Hint) { mp_pId = mp_ById.f_FindEqual(_Hint.m_pEntry->m_V); } // C: a key computed from what holds an element pointer
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:44: warning: 'mp_ById' is given away here, to 'f_FindEqual{{.*}}
		void f_W1(CHint const &_Hint) { mp_pId = mp_ById.f_FindByHint(_Hint); }            // W: an undeclared parameter given what can give back
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:44: warning: 'mp_pId' is declared to point to an entry of 'mp_ById' (DMibActorEntriesOf), but what is g{{.*}}
		void f_W2(CHint const &_Hint) { mp_pId = mp_ById.f_FindHinted(_Hint); }            // W: reported in f_FindHinted at its return
		void f_W3(CApp &_Other, CDesc const *_pDesc) { mp_pDesc = _Other.mp_ByDesc.f_FindEqual(_pDesc); } // W: another object's map
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:61: warning: 'mp_ByDesc' is given away here, to 'f_FindEqual{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:61: warning: 'mp_pDesc' is declared to point to an entry of 'mp_ByDesc' (DMibActorEntriesOf), but what {{.*}}
	};
}

namespace NDefaultInPlace
{
	struct CE { int m_V = 0; };
	template <typename t_CValue>
	struct TCList
	{
		using value_type = t_CValue;
		t_CValue *f_Find(int _Key) { return fg_ModelResult<t_CValue *>(*this); }
		CE *mp_pFirst = nullptr;
	};
	template <typename tf_CFunction>
	bool fg_Visit(int _X, DMibRunsGivenFunctionInPlace tf_CFunction &&_fOnValid) // C: only called before it returns
	{
		if (_X)
			_fOnValid(_X);
		return _X != 0;
	}
	inline int (*g_pfKept)(int) = nullptr;
	template <typename tf_CFunction>
	bool fg_VisitKeeps(int _X, DMibRunsGivenFunctionInPlace tf_CFunction &&_fOnValid) // W: a false declaration
	{
		static tf_CFunction s_fKept = _fOnValid;
// CHECK-MESSAGES-CALL: :[[@LINE-1]]:33: warning: 'fg_VisitKeeps' is declared to call the callable it is given only before it returns (DMibR{{.*}}
		return _X != 0;
	}
	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCList<CE> mp_List;
		DMibActorEntriesOf(mp_List) CE *mp_pCurrent = nullptr;
		void f_Credited(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // C: the closure judged as called in place
		void f_FalseDeclaration(int _Key) { CE *p = mp_List.f_Find(_Key); fg_VisitKeeps(_Key, [&](int) { mp_pCurrent = p; }); } // C here; the callee's declaration is reported in its body
		void f_Undeclared(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Later([&] { mp_pCurrent = p; }); } // W: given to a callee not declared so
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:92: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		template <typename F> static void fg_Later(F &&_f);
	};
}
