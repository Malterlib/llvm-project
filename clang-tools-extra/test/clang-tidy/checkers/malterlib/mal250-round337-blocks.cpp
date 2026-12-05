// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -check-suffix=KEEPS -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// Round 337, keeps-function finding 1: an Objective-C block is a closure
// that leaves. Its body is walked and verified like a lambda's in every list,
// what it captures is judged like a capture by a lambda that leaves (by copy,
// or by reference for __block), and it is never called in place. Lines
// marked // W must warn in one of the checks, // C must stay clean in all.
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
TCFuture<int> fg_Suspend();
void fg_Store(void (^_pBlock)());
void fg_StoreInt(int (^_pBlock)());

// A: a DMibSetInConstructor member changed in a block, also one made in the
// constructor, which leaves.
struct CA : CActor
{
	CA()
	{
		m_Fixed = 1; // C
		fg_Store(^{ m_Fixed = 2; }); // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	}
	void f_Lambda() { [&] { m_Fixed = 3; }(); } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	void f_Block() { ^{ m_Fixed = 4; }(); } // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:22: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	void f_Read() { fg_StoreInt(^{ return m_Fixed; }); } // C
	DMibSetInConstructor int m_Fixed = 0;
};

// B: static storage, also a __block local changed in a block.
struct CDescription { int m_Id = 0; };
inline constexpr CDescription gc_Description{1};
void fg_Need(DMibStaticStorage CDescription const *_p);
void fg_BlockUse()
{
	CDescription Local;
	fg_Store(^{ fg_Need(&Local); }); // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:22: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	fg_Store(^{ fg_Need(&gc_Description); }); // C
}
void fg_ByReference()
{
	CDescription Local;
	__block CDescription const *p = &gc_Description;
	^{ p = &Local; }();
	fg_Need(p); // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
}
void fg_ByCopy()
{
	CDescription const *p = &gc_Description;
	fg_Store(^{ fg_Need(p); }); // C the copy is what p was where the block is made
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:22: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
}
DMibStaticStorage CDescription const *fg_BlockReturn()
{
	CDescription Local;
	(void)^{ return &Local; }; // C a return of the block, not of the function
	return &gc_Description; // C
}

// B: entries of.
struct CEntry { int m_Value = 0; };
inline CEntry g_Foreign;
namespace NB { template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst() { return fg_ModelResult<T *>(*this); } }; }
struct CApp : CPhaseActor
{
	void f_Inside()
	{
		fg_Store(^{ m_pCurrent = &g_Foreign; }); // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:28: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
		fg_Store(^{ m_pCurrent = mp_Pool.f_GetFirst(); }); // C
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:28: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given t{{.*}}
	}
	void f_ByReference()
	{
		__block CEntry *pEntry = mp_Pool.f_GetFirst();
		^{ pEntry = &g_Foreign; }();
		m_pCurrent = pEntry; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
	}
	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};

// C: a kept function captured by a block.
struct CF { TCFuture<int> operator()() const; };
DMibKeepsGivenFunction void fg_Block(CF _f)
{
	fg_Store(^{ _f(); }); // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:11: warning: 'fg_Block' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f'{{.*}}
}
DMibKeepsGivenFunction void fg_BlockInPlace(CF _f)
{
	^{ _f(); }(); // W a block is never called in place
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:2: warning: 'fg_BlockInPlace' is declared to keep the callable it is given (DMibKeepsGivenFunction), b{{.*}}
}
DMibKeepsGivenFunction TCFuture<int> fg_Given(CF _f)
{
	co_return co_await _f(); // C
}

// D: a return of thread-local data.
struct CPlain { int m_Value; };
CPlain g_Shared;
DMibReturnsThreadLocal CPlain &fg_Hidden();
DMibReturnsThreadLocal inline CPlain *fg_ThreadByReference()
{
	__block CPlain *p = &fg_Hidden();
	^{ p = &g_Shared; }();
	return p; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:9: warning: 'fg_ThreadByReference' is declared to return thread-local data of the thread that calls it{{.*}}
}
DMibReturnsThreadLocal inline CPlain *fg_ThreadBlockReturn()
{
	(void)^{ return &g_Shared; }; // C a return of the block
	return &fg_Hidden(); // C
}

// The credit side: a pointer into the actor's data.
namespace NR337 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CTest : CActor
{
	TCFuture<int> f_ByReference()
	{
		__block int const *p = f_Part();
		^{ p = &mp_Plain[0]; }();
		int const *pUse = p;
		co_await fg_Suspend();
		co_return *pUse; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:14: warning: 'pUse' refers into the data of the actor and is used after a suspension, during which othe{{.*}}
	}
	TCFuture<int> f_Stable()
	{
		int const *p = f_Part();
		co_await fg_Suspend();
		co_return *p; // C
	}
	TCFuture<int> f_InBlock()
	{
		int const *p = &mp_Plain[0];
		fg_StoreInt(^{ return *p; });
		co_await fg_Suspend();
		co_return 0; // C
	}
	DMibReturnsPart(mp_Fixed) int const *f_Part() const;
	DMibSetInConstructor NR337::TCVector<int> mp_Fixed;
	TCMap<int, int> mp_Plain;
};
