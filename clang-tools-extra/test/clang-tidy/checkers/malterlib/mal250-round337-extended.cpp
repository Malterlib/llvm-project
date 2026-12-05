// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 337, static-storage finding 1: a reference that extends a
// temporary's lifetime goes through exactly the path of a local of the
// temporary's type made with its value (lines marked // W must warn in one
// of the two checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
TCFuture<int> fg_Suspend();
struct CDescription { int m_Id = 0; };
inline constexpr CDescription gc_Description{1};
void fg_Need(DMibStaticStorage CDescription const *_p);
struct CHolder { DMibStaticStorage CDescription const *m_p = nullptr; };
void fg_Assigned(CHolder &_Holder)
{
	CDescription Local;
	CDescription const *&&r = &gc_Description;
	r = &Local;
	fg_Need(r); // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	_Holder.m_p = r; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but wh{{.*}}
}
void fg_Cast()
{
	CDescription Local;
	auto &&r = static_cast<CDescription const *>(&gc_Description);
	r = &Local;
	fg_Need(r); // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
}
void fg_Address()
{
	CDescription Local;
	CDescription const *&&r = &gc_Description;
	CDescription const **pp = &r;
	*pp = &Local;
	fg_Need(r); // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
}
DMibStaticStorage CDescription const *fg_Return()
{
	CDescription Local;
	auto &&r = static_cast<CDescription const *>(&gc_Description);
	r = &Local;
	return r; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:9: warning: 'fg_Return' is declared to give what has static storage duration (DMibStaticStorage), but {{.*}}
}
void fg_Const()
{
	CDescription const *const &r = &gc_Description;
	fg_Need(r); // C the const form
}
struct CEntry { int m_Value = 0; };
inline CEntry g_Foreign;
namespace NB { template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst() { return fg_ModelResult<T *>(*this); } }; }
namespace NR337 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CApp : CPhaseActor
{
	void f_Entries()
	{
		CEntry *&&r = mp_Pool.f_GetFirst();
		r = &g_Foreign;
		m_pCurrent = r; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
	}
	void f_Path(CApp &_Other)
	{
		NB::TCPool<CEntry> *&&pPool = &mp_Pool;
		pPool = &_Other.mp_Pool;
		m_pCurrent = pPool->f_GetFirst(); // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
	}
	TCFuture<int> f_Credit()
	{
		CDescription const *&&r = &gc_Description;
		r = &mp_Entries[0];
		CDescription const *pUse = r;
		co_await fg_Suspend();
		co_return pUse->m_Id; // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'pUse' refers into the data of the actor and is used after a suspension, during which othe{{.*}}
	}
	TCFuture<int> f_StableControl()
	{
		int const *&&r = f_Part();
		int const *pUse = r;
		co_await fg_Suspend();
		co_return *pUse; // C (reported by 31f22b1feb8a, which credited no such reference)
	}
	TCFuture<int> f_Stable()
	{
		int const *&&r = f_Part();
		r = &mp_Plain[0];
		int const *pUse = r;
		co_await fg_Suspend();
		co_return *pUse; // W (reported by 31f22b1feb8a only as its control was)
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:14: warning: 'pUse' refers into the data of the actor and is used after a suspension, during which othe{{.*}}
	}
	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
	TCMap<int, CDescription> mp_Entries;
	DMibReturnsPart(mp_Fixed) int const *f_Part() const;
	DMibSetInConstructor NR337::TCVector<int> mp_Fixed;
	TCMap<int, int> mp_Plain;
};
