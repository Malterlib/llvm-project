// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 24, item 1: DMibActorEntriesOf under the new engine, the object
// paths: members of bases, casts to a base, local pointers to `this`, an
// explicit object (no path, as the old engine has it: disagreement 7), a
// base's member while the object is made (no source, as the old engine has
// it: disagreement 6), an intrusive form on a class not declared so.
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
namespace NP
{
	template <typename T> struct TCPool { T *f_GetFirst() { return fg_ModelResult<T *>(*this); } T const *f_GetFirst() const; T &f_Get(int) { return fg_ModelResult<T &>(*this); } T const &f_Get(int) const; };
	template <typename T> struct DMibIntrusiveCollection TCIntrusive
	{
		using value_type = T;
		T *f_Pop();
		void f_InsertLast(T *_p);
	};
	template <typename T> struct TCNotIntrusive
	{
		using value_type = T;
		T *f_Pop();
	};
}
struct CBase
{
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NP::TCIntrusive<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pBase = nullptr;
	CBase() = default;
	CBase(CBase const &) = delete;
	CBase &operator = (CBase const &) = delete;
};
struct CApp : CPhaseActor, CBase
{
	CApp()
		: m_pEarly(mp_FreeLater.f_Pop()) // h-collection-under-initialization W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_pEarly' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not{{.*}}
		, m_pEarly2(mp_PoolLater.f_GetFirst()) // h-member-under-initialization W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_pEarly2' is declared to point to an entry of 'mp_PoolLater' (DMibActorEntriesOf), but what is given to it here m{{.*}}
	{
	}
	CApp(int)
		: m_pEarly(mp_Pool.f_GetFirst()) // h-base-member-has-value C
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_pEarly' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not{{.*}}
	{
	}
	void f_Base()
	{
		m_pBase = mp_Pool.f_GetFirst(); // p-inherited-member C
		m_pBase = mp_Free.f_Pop(); // p-inherited-collection C
		static_cast<CBase &>(*this).m_pBase = static_cast<CBase &>(*this).mp_Pool.f_GetFirst(); // p-cast-to-base C
		m_pBase = mp_Pool.f_GetFirst() ? mp_Pool.f_GetFirst() : nullptr; // p-conditional-test C
		m_pRef = &mp_Pool.f_Get(0); // p-const-twin-reference C
	}
	void f_Explicit(this CApp &_Self)
	{
		_Self.m_pBase = _Self.mp_Pool.f_GetFirst(); // p-explicit-object C
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_pBase' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
	}
	void f_ConstMember() const
	{
		CEntry const *p = mp_Pool.f_GetFirst(); // p-const-read C
		(void)p;
	}
	void f_Shadow(CApp &_Other)
	{
		auto *pSelf = this;
		pSelf->m_pBase = pSelf->mp_Pool.f_GetFirst(); // p-local-pointer-this C
		auto *pOther = &_Other;
		pOther->m_pBase = pSelf->mp_Pool.f_GetFirst(); // p-local-pointer-other W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_pBase' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
		CApp *pMaybe = this;
		if (m_pBase)
			pMaybe = &_Other;
		pMaybe->m_pBase = mp_Pool.f_GetFirst(); // p-local-pointer-reassigned W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_pBase' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
	}
	DMibActorEntriesOf(mp_Pool) CEntry *m_pEarly = nullptr;
	DMibActorEntriesOf(mp_PoolLater) CEntry *m_pEarly2 = nullptr;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pRef = nullptr;
	DMibActorEntriesOf(mp_Pool) NP::TCIntrusive<CEntry> mp_FreeLater;
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_PoolLater;
	DMibActorEntriesOf(mp_Pool) NP::TCNotIntrusive<CEntry> mp_NotIntrusive; // b-intrusive-not-declared W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'mp_NotIntrusive' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf) as an intrusive collection, but its{{.*}}
};
