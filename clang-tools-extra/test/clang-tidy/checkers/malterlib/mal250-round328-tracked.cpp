// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 328, the one routine for the value of a local at a use: entries-of
// findings 1 and 2 and stable finding 2 (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_Link; };
inline CEntry g_Foreign;
inline int g_Static = 0;
namespace NR328
{
	template <typename T> struct TCPool
	{
		struct CIterator
		{
			T &operator * () const;
			T *operator -> () const;
			CIterator &operator ++ ();
			void f_Repoint(TCPool &_Other);
		};
		T &f_InsertLast();
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		CIterator f_GetIterator();
		CIterator f_GetIterator() const;
	};
	template <typename T> struct TCFree { void f_InsertLast(T *_p); };
}
inline NR328::TCPool<CEntry> g_OtherPool;
struct CState : CPhaseActor
{
	// Entries 1: a reference to a slot followed only through bare names.
	void f_References(bool _b)
	{
		CEntry *pA = mp_Pool.f_GetFirst();
		CEntry *const &r1 = pA;
		CEntry *const &r2 = r1;
		pA = &g_Foreign;
		m_pCurrent = r2; // W (not reported by f96f1eb2df4c) the slot's value at the use
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool'{{.*}}
		CEntry *pB = mp_Pool.f_GetFirst();
		CEntry *const &r3 = _b ? pA : pB;
		m_pCurrent = r3; // W a conditional naming local slots proves nothing
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool'{{.*}}
		CEntry *pC = mp_Pool.f_GetFirst();
		CEntry *const &r4 = pC;
		m_pCurrent = r4; // C
	}
	// Entries 2: an iterator changed by a member call proves nothing.
	void f_Iterators()
	{
		auto It = mp_Pool.f_GetIterator();
		It.f_Repoint(g_OtherPool);
		m_pCurrent = &*It; // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool'{{.*}}
		auto It2 = mp_Pool.f_GetIterator();
		It2.operator=(g_OtherPool.f_GetIterator());
		m_pCurrent = &*It2; // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool'{{.*}}
		auto It3 = mp_Pool.f_GetIterator();
		m_pCurrent = &*It3; // C
	}
	// The DMibStaticStorage twin of entries 1.
	void f_Static()
	{
		int Local = 0;
		int const *pS = &g_Static;
		int const *const &rS = pS;
		int const *const &rS2 = rS;
		pS = &Local;
		m_pStatic = rS2; // W (not reported by f96f1eb2df4c) through another reference
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_pStatic' is declared to point to what has static storage{{.*}}
	}
	DMibStaticStorage int const *m_pStatic = nullptr;
	DMibActorEntries(Destroy) NR328::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
// Stable 2: list E, an iterator of an owner's accessor in a tracked local.
namespace NR328
{
	template <typename T> struct TCVector
	{
		struct CIterator { T &operator * () const; T *operator -> () const; };
		CIterator f_Find(int);
	};
}
struct CPoint { int m_X = 0; };
struct CBag { NR328::TCVector<CPoint> m_Points; };
CPoint &fg_Deref(DMibReturnsPart() CBag &_Bag)
{
	auto It = _Bag.m_Points.f_Find(1);
	return *It; // C (reported by f96f1eb2df4c)
}
int *fg_Member(DMibReturnsPart() CBag &_Bag)
{
	auto It = _Bag.m_Points.f_Find(1);
	return &It->m_X; // C (reported by f96f1eb2df4c)
}
