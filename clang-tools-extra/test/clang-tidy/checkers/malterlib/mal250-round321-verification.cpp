// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CTwins;CGet'}}" -- -I %S/Inputs
// CTwins, CGet are declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// Round 321 VERIFICATION shapes (round321-condensed.md V01-V63), each where it
// isn't covered by mal250-verify-*.cpp, answered by the line of
// VERIFY-GRAMMAR.md that settles it (accepted, marked C; reported, marked W).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);

struct CEntry { int m_Value = 0; };
inline CEntry g_Foreign;
inline int g_Static;
namespace std
{
	template <typename T> void swap(T &_Left, T &_Right);
	template <typename T, typename U> T exchange(T &_Object, U &&_New);
}
namespace NV
{
	template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst() { return fg_ModelResult<T *>(*this); } T &operator [] (int); };
	template <typename T> struct TCView { T &operator [] (int); };
	template <typename T> struct TCProxy { TCProxy &operator = (T) const; };
	template <typename T> struct TCOneSlot { using value_type = T; T m_Slot; };
	template <typename T> struct TCIndex
	{
		using value_type = T;
		T &operator [] (int);
		void f_Seed() const;
		TCProxy<T> at(int) const;
		TCView<T> f_View(CEntry *);
		void insert(CEntry);
	};
}
void fg_ReadKnown(CEntry *&_rp);
void fg_Need(DMibStaticStorage int const *_p);
void fg_Set(int const *&_rp);

struct CEntries : CPhaseActor
{
	CEntries() {}
	CEntries(CEntries const &) = default;
	CEntries &operator = (CEntries const &) = default;
	void f_Take(DMibActorEntriesOf(mp_Pool) CEntry *_p);
	void f_Shapes(bool _b, CEntries const &_Source)
	{
		CEntry *p = &mp_Pool[0];
		fg_ReadKnown(p);
		m_pCurrent = p; // W V01 the call binds a non-const reference: untracked
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		CEntry *p1 = &mp_Pool[0];
		CEntry *p2 = &mp_Pool[1];
		CEntry *&r = _b ? p1 : p2;
		m_pCurrent = r; // W V02
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		mp_Index.f_Seed(); // C V03 a const member function is a read (a limit)
		mp_Index.at(0) = &g_Foreign; // C V04 likewise
		mp_Index.f_View(&mp_Pool[0])[0] = &g_Foreign; // W V05 a view given back by a non-const member function
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		mp_Index.insert(CEntry{42}); // W V06 an element by value
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		[this, p1]() mutable { m_pCurrent = p1; }(); // W V12 a capture of a mutable lambda
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		[this](CEntry *_p) { m_pCurrent = _p; }(&mp_Pool[1]); // W V15 a parameter of an in-place lambda is a boundary
		m_pCurrent = __builtin_addressof(mp_Pool[0]); // C V16 clang's addressof
		// V17 (round 325): an actor isn't copyable; a class with such members is told by the class rule of B
		auto &[Slot] = mp_One; // W V18 a non-const reference to an annotated collection
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_One' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: 'mp_One' is declared to hold entries of 'mp_Pool' (DMibActor{{.*}}
		Slot = &g_Foreign;
		const NV::TCIndex<CEntry *> CEntries::*pIndex = &CEntries::mp_Index; // W V19 a pointer to an annotated member, also to const
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: a pointer to 'mp_Index', a member declared to hold entries o{{.*}}
		(void)pIndex;
		CEntry *&rpAlias = mp_Index[0]; // W V20 a slot not loaded at once
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
		CEntry *pLoaded = rpAlias;
		f_Take(pLoaded);
	}
	DMibActorEntries(Destroy) NV::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NV::TCIndex<CEntry *> mp_Index;
	DMibActorEntriesOf(mp_Pool) NV::TCOneSlot<CEntry *> mp_One;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};

// V07, V08: aggregate initialization of a new object is on no path.
struct CCell { DMibActorEntriesOf(mp_Pool) CEntry *m_pEntry = &g_Foreign; DMibActorEntries(Destroy) NV::TCPool<CEntry> mp_Pool; }; // W V07 a default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'CCell' declares 'm_pEntry', a member declared to hold entri{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'm_pEntry' is declared to point to an entry of 'mp_Pool' (DM{{.*}}
struct CPair { DMibActorEntriesOf(mp_Pool) CEntry *m_pEntry; DMibActorEntries(Destroy) NV::TCPool<CEntry> mp_Pool; };
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'CPair' declares 'm_pEntry', a member declared to hold entri{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'm_pEntry' is declared to point to an entry (DMibActorEntriesOf), but has no default member initializer{{.*}}
inline void fg_Aggregates(NV::TCPool<CEntry> &_Pool)
{
	CPair Brace{&_Pool[0]}; // W V08
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_pEntry' is declared to point to an entry of 'mp_Pool' (DM{{.*}}
	CPair Paren(&_Pool[0]); // W V08
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_pEntry' is declared to point to an entry of 'mp_Pool' (DM{{.*}}
	(void)Brace;
	(void)Paren;
}

// V09: two non-virtual base subobjects aren't one object path.
struct CStore { DMibActorEntries(Destroy) NV::TCPool<CEntry> mp_Pool; DMibActorEntriesOf(mp_Pool) CEntry *m_pSlot = nullptr; void f_Put(DMibActorEntriesOf(mp_Pool) CEntry *_p); };
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'CStore' declares 'm_pSlot', a member declared to hold entri{{.*}}
struct CLeft : CStore {};
struct CRight : CStore {};
struct CBoth : CLeft, CRight
{
	void f_Mixed()
	{
		CLeft &l = *this;
		CRight &r = *this;
		l.f_Put(r.mp_Pool.f_GetFirst()); // W V09
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActo{{.*}}
		l.f_Put(l.mp_Pool.f_GetFirst()); // C the same base subobject
		CLeft::m_pSlot = CRight::mp_Pool.f_GetFirst(); // W V09
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_pSlot' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	}
};

// V23: a default constructor with default arguments makes it empty.
struct CEmptyIndex { CEmptyIndex(int = 0); using value_type = CEntry *; };
struct CDefaults : CPhaseActor
{
	CDefaults() : mp_Index{} {} // W (round 326: a construction given a defaulted argument isn't empty) V23
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
	DMibActorEntries(Destroy) NV::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEmptyIndex mp_Index;
};

// DMibSetInConstructor.
struct CReset { CReset(); CReset(CReset const &); DMibSetInConstructor int m_Value = 0; };
void fg_Reset(int *&_rp);
int *g_pKept;
struct CFixed : CActor
{
	CFixed() try
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'CFixed' is not analysed by the malterlib checks because it uses a function-try-block of a construct{{.*}}
	{
		g_pKept = &m_Value; // W (round 348) V27 a function-try-block constructor is the constructor, and a non-const view that leaves it is reported
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Value' is declared to change only while its object is made (DMibSetInConstructor), but is changed{{.*}}
		m_Value = 1; // C
	}
	catch (...)
	{
		throw;
	}
	int m_First = ((void)f_Start(), 0); // C V31 a start in a default member initializer
	TCFuture<int> f_Start();
	void f_Reset()
	{
		auto p = &m_Value;
		fg_Reset(p); // W V24 a view made untracked
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Value' is declared to change only while its object is mad{{.*}}
		g_pKept = p;
	}
	struct CTwins { int f() const = delete; int f() const volatile; int f(); int g() const; int g() const volatile; int g(); };
	void f_Twins()
	{
		(void)m_Twins.f(); // W V38 a deleted const twin isn't callable
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_Twins' is declared to change only while its object is mad{{.*}}
		(void)m_Twins.g(); // W (audit of the differential) V38 an unambiguous const twin beside a const volatile one
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_Twins' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	}
	struct CGet { int *get(); void get() const; };
	int f_VoidTwin() { return *m_Get.get(); } // C V41 the result is the call's
	struct CView { int *p; };
	struct CViews { CView get(); CView get() const; };
	void f_ViewField() { *m_Views.get().p = 1; } // W V47 a data member of a handle isn't a listed use
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_Views' is declared to change only while its object is mad{{.*}}
	DMibSetInConstructor CTwins m_Twins;
	DMibSetInConstructor CGet m_Get;
	DMibSetInConstructor CViews m_Views;
	DMibSetInConstructor int m_Value = 0;
};
namespace NUpdate { void fg_Update(int &); }
using NUpdate::fg_Update;
namespace NUpdate { void fg_Update(int const &); }
struct CFreeTwin : CActor
{
	void f() { fg_Update(m_Value); } // W V39 a twin declared after the using-declaration isn't visible through it
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_Value' is declared to change only while its object is mad{{.*}}
	DMibSetInConstructor int m_Value = 0;
};
struct CHolders : CActor
{
	struct CInner { CInner(); CInner(CInner &&); CInner &operator = (CInner &&) = default; DMibSetInConstructor CReset m_Reset; CReset m_Data[1]; };
	struct COuter { CInner m_Inner; };
	void f_Moves(COuter &_Other)
	{
		COuter Taken(static_cast<COuter &&>(_Other)); // C (audit of the differential: runs a user-written move constructor, judged in its own body) V42 a defaulted move of what holds it
		std::exchange(m_Outer, COuter{}); // W (audit of the differential) (restored after the audit of the differential) V44
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Reset' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'm_Value' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
		std::swap(m_Array, m_Array); // W (audit of the differential) (restored after the audit of the differential) V45 an array of holders
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Reset' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'm_Value' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
		m_Pair.m_Inner = CInner(); // W (audit of the differential) (restored after the audit of the differential) V48 not generic code
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Reset' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'm_Value' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
		(void)Taken;
	}
	COuter m_Outer;
	CInner m_Array[2];
	COuter m_Pair;
};
struct CReturns : CActor
{
	struct CResult
	{
		struct promise_type
		{
			CResult get_return_object();
			std::suspend_never initial_suspend() noexcept;
			std::suspend_never final_suspend() noexcept;
			void return_value(int &&);
			void unhandled_exception();
		};
	};
	CResult f() { co_return static_cast<int &&>(m_Value); } // W V46 co_return as non-const
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_Value' is declared to change only while its object is mad{{.*}}
	DMibSetInConstructor int m_Value = 0;
};

// DMibStaticStorage.
inline void fg_Statics(bool _b, DMibStaticStorage int const *_pAnnotated)
{
	int Local = 0;
	int const *p = &g_Static;
	int const *const &rp = p;
	p = &Local;
	fg_Need(rp); // W V49 what the slot holds where it is used
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	int const *pSet = &g_Static;
	fg_Set(pSet);
	fg_Need(pSet); // W V50 untracked by a non-const reference
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	fg_Need(static_cast<int const *&&>(_pAnnotated)); // W V56 a cast to an rvalue reference isn't a move
	int const **pp = &_pAnnotated; // W V56 a pointer to the slot stored
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: '_pAnnotated' is declared to point to what has static storag{{.*}}
	(void)pp;
	int const *pStep = &g_Static;
	fg_Need(++pStep); // C V57 a proven pointer stepped
	fg_Need(pStep += 1); // C V57
	[_pAnnotated]() mutable { fg_Need(_pAnnotated); }(); // W V61 a copy in a mutable lambda
}
inline void fg_ByValue(int const *_p)
{
	_p = &g_Static;
	fg_Need(_p); // C V59 a by-value parameter assigned what is proven
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
}
struct CBox { ~CBox(); DMibStaticStorage int const *get(); };
DMibStaticStorage inline int const *fg_Returned() { return CBox{}.get(); } // C V60 the call is annotated
DMibStaticStorage inline int const *fg_ReturnedLambda() { int x = 0; return [&] { return &x; }(); } // W V60
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'fg_ReturnedLambda' is declared to give what has static stor{{.*}}

// V21: a member with both annotations has no constructor exemption for its
// entries; the pointer to it is formed.
struct CCombined : CPhaseActor
{
	CCombined()
	{
		(this->*&CCombined::m_pSlot) = &g_Foreign; // W V21
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to 'm_pSlot', a member declared to hold entries of{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: 'm_pSlot' is declared to point to an entry of 'mp_Pool' (DMi{{.*}}
	}
	DMibActorEntries(Destroy) NV::TCPool<CEntry> mp_Pool;
	DMibSetInConstructor DMibActorEntriesOf(mp_Pool) CEntry *m_pSlot = nullptr;
};
