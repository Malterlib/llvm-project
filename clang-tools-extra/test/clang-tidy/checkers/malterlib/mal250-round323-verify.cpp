// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 323: stable-members 2 and 3, static-storage 3, entries-of 1, 2 and 3
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
TCFuture<int> fg_Suspend();

// Stable 2: DMibReturnsPart(Member) naming a reference, mutable or static
// member is a misuse, credited nowhere.
inline int g_Value = 0;
struct CNamed
{
	DMibReturnsPart(m_rValue) int &f_Ref() const { return m_rValue; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'f_Ref' is declared to return a part of its member 'm_rValue{{.*}}
	DMibReturnsPart(m_Cache) int &f_Cache() const { return m_Cache; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'f_Cache' is declared to return a part of its member 'm_Cach{{.*}}
	DMibReturnsPart(ms_Value) int &f_Static() const { return ms_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'f_Static' is declared to return a part of its member 'ms_Va{{.*}}
	DMibReturnsPart() int &f_Get() const { return f_Ref(); } // W what a misuse gives isn't a part
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'f_Get' is declared to return a part of what it is given (DM{{.*}}
	int &m_rValue;
	mutable int m_Cache = 0;
	static int ms_Value;
};

// Stable 3: an explicit specialization is verified only when it is
// declared so itself.
template <typename T> struct TCPart
{
	DMibReturnsPart(m_Value) T const &f_Get() const;
	T m_Value;
};
template <> inline int const &TCPart<int>::f_Get() const { return g_Value; } // C not declared so itself: not verified, credited nowhere
inline int const &g_rUse = TCPart<int>().f_Get();

// Static 3: a call of a function declared DMibStaticStorage that returns a
// reference is proven.
struct CDescription { int m_Id = 0; };
inline constexpr CDescription gc_Description{1};
DMibStaticStorage CDescription const &fg_StaticRef();
void fg_NeedRef(DMibStaticStorage CDescription const &_r);
void fg_Need(DMibStaticStorage CDescription const *_p);
DMibStaticStorage CDescription const &fg_PassRef() { return fg_StaticRef(); } // C
void fg_Static3()
{
	fg_NeedRef(fg_StaticRef()); // C
	fg_Need(&fg_StaticRef()); // C
}

// Entries-of 2 and 3, and 1 of lists A and B.
struct CEntry { int m_Value = 0; };
inline CEntry g_Foreign;
namespace NR323
{
	template <typename T> struct TCPool
	{
		struct CIterator { T &operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		T *f_Or(T *const &_pOther) { return fg_ModelResult<T *>(*this); }
		CIterator begin();
		CIterator end();
	};
}
struct CEntries : CPhaseActor
{
	void f_Lambda()
	{
		CEntry *p = mp_Pool.f_GetFirst();
		[&] { p = &g_Foreign; m_pCurrent = p; }(); // W a local assigned in a lambda proves nothing
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	}
	void f_FixedLambda()
	{
		int *p = &m_Plain;
		[&] { p = &mp_Fixed; *p = 1; }(); // W an escape where it becomes untracked
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
	}
	void f_Accessor(CEntry *_pOther)
	{
		m_pCurrent = mp_Pool.f_Or(_pOther); // W an accessor that can give back what it is given
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	}
	// Entries-of 3: a coroutine's result annotation is about what its future gives.
	DMibActorEntriesOf(mp_Pool) TCFuture<CEntry *> fp_FindForeign()
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'fp_FindForeign' is a coroutine declared to give an entry (D{{.*}}
	{
		co_await fg_Suspend();
		co_return &g_Foreign; // C (round 326: a result annotation on a coroutine is a misuse, credited nowhere)
	}
	DMibActorEntriesOf(mp_Pool) TCFuture<CEntry *> fp_Find()
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'fp_Find' is a coroutine declared to give an entry (DMibActo{{.*}}
	{
		co_await fg_Suspend();
		co_return mp_Pool.f_GetFirst(); // C
	}
	DMibActorEntries(Destroy) NR323::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
	DMibSetInConstructor int mp_Fixed = 0;
	int m_Plain = 0;
};
DMibStaticStorage TCFuture<CDescription const *> fg_CoStatic(bool _b)
{
	co_await fg_Suspend();
	CDescription const *pLocal = nullptr;
	if (_b)
		co_return &gc_Description; // C
	co_return pLocal; // C null
}
DMibStaticStorage TCFuture<CDescription const *> fg_CoForeign(CDescription const *_p)
{
	co_await fg_Suspend();
	co_return _p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'fg_CoForeign' is declared to give what has static storage d{{.*}}
}
