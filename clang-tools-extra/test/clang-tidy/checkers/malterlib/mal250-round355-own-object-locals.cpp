// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 355, entries-of finding 1: the argument's own object is found
// THROUGH the body's locals (argumentOwnObjects): a local reference or
// pointer by what it names (the verifier's localPath), each arm of a
// conditional, the worst counting. At a declaration boundary (a parameter, a
// member) the declared type is the answer, a stated limit (lines marked // W
// must warn in one of the checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { CIntrusiveTestLink m_Link; int m_Client = 0; };
struct CKeyBase { int m_X = 0; };
struct CKeyDerived : CKeyBase { CEntry *m_p = nullptr; };
struct CKey { int m_X; };
struct CKeyHolder : CKey { int *m_pInto; };
inline CKeyHolder g_Key;
struct CFnBase { int m_X = 0; };
struct CFn : CFnBase { int operator()() const; };
namespace NR355O
{
	template <class T> struct TCLinkedList { T &f_InsertLast(); T *f_GetFirst(); T const *f_GetFirst() const; void f_Clear(); };
	template <class T> struct TCVec { T &operator[](int); T const *f_Find(CKey const &_Key) const; };
	template <class T> struct TCIndex
	{
		T &f_Get(int);
		T const &f_Get(int) const;
		T f_FindB(CKeyBase const &) const;
		void f_Apply(CFnBase const &);
		void f_Apply(CFnBase const &) const;
	};
}
struct CP : CDistributedAppActor
{
	void f_Verify(CEntry *_pUnknown, bool _b, CKeyBase const &_Key)
	{
		m_KD.m_p = _pUnknown;
		CKeyBase const &rBase = m_KD;
		m_pCur = mp_Index.f_FindB(m_KD); // W: control: the derived key directly
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may {{.*}}
		m_pCur = mp_Index.f_FindB(rBase); // W (not reported by 8fe8fa338d25): through a local reference
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may {{.*}}
		CKeyBase const &rBase2 = rBase;
		m_pCur = mp_Index.f_FindB(rBase2); // W (not reported by 8fe8fa338d25): through two local references
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may {{.*}}
		CKeyBase const *pBase = &m_KD;
		m_pCur = mp_Index.f_FindB(*pBase); // W (not reported by 8fe8fa338d25): through a local pointer
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may {{.*}}
		m_pCur = mp_Index.f_FindB(_b ? m_KD : m_KB); // W (not reported by 8fe8fa338d25): either arm of a conditional
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:12: warning: 'm_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may {{.*}}
		m_pCur = mp_Index.f_FindB(m_KB); // C: a plain key
		m_pCur = mp_Index.f_FindB(_Key); // C: a parameter of the base type, given on (a declaration boundary)
	}
	void f_Callable(CFn const &_Fn)
	{
		CFnBase const &rFn = _Fn;
		mp_Index.f_Apply(rFn); // W (not reported by 8fe8fa338d25): a callable through a local reference to a base
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:20: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not{{.*}}
	}
	TCFuture<int> f_Guarded()
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		m_KD.m_p = &mp_Vec[0];
		CKeyBase const &rBase = m_KD;
		CEntry *p = mp_Index.f_FindB(rBase);
		co_await fg_Suspend();
		co_return p->m_Client; // W (not reported by 8fe8fa338d25): the credit under the Destroy guard, through a local reference
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_GuardedParameter(CKeyBase const &_Key)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Index.f_FindB(_Key);
		co_await fg_Suspend();
		co_return p->m_Client; // C: a parameter of the base type (a declaration boundary)
	}
	TCFuture<int> f_Stable()
	{
		g_Key.m_pInto = &mp_Changing[0];
		CKey const &rKey = g_Key;
		int const *p = mp_Frozen.f_Find(rKey);
		co_await fg_Suspend();
		co_return *p; // W: the stability credit, through a local reference
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	CKeyDerived m_KD;
	CKeyBase m_KB;
	NR355O::TCVec<CEntry> mp_Vec;
	NR355O::TCVec<int> const mp_Frozen;
	NR355O::TCVec<int> mp_Changing;
	DMibActorEntries(Destroy) NR355O::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR355O::TCIndex<CEntry *> mp_Index;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCur = nullptr;
};
