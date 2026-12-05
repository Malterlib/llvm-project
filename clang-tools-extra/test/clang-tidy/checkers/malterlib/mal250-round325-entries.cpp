// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 325, entries-of findings 1, 2 and 4 (lines marked // W must warn,
// // C must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
namespace NR325
{
	template <typename T> struct TCPool
	{
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		T *f_FindLike(int, ...) { return fg_ModelResult<T *>(*this); }
	};
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		TCFree(T *_pFirst = nullptr);
		TCFree(TCFree const &_Other, T *_pExtra = nullptr);
		TCFree &operator = (TCFree const &_Other);
		void f_InsertLast(T *_p);
	};
	// A collection of pointers to entries.
	template <typename T> struct TCPointers;
	template <typename T> struct TCPointers<T *>
	{
		T *f_PopFirst();
		T &f_First() const;
		void f_Insert(T *_p);
	};
}
struct CEntries : CPhaseActor
{
	// 1: empty only given nothing; every argument of a construction judged
	// like one of a call on it.
	CEntries()
		: mp_Free(&g_Foreign) // W (not reported by 089697b9a0c8)
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		, mp_Free2() // W (round 326: a construction given a defaulted argument isn't empty)
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Free2' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
	{
	}
	void f_Assign()
	{
		mp_Free = NR325::TCFree<CEntry>(mp_Pool.f_GetFirst()); // C an entry
		mp_Free = NR325::TCFree<CEntry>(&g_Foreign); // W (not reported by 089697b9a0c8)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free = &g_Foreign; // W (not reported by 089697b9a0c8) converting
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free = {&g_Foreign}; // W (not reported by 089697b9a0c8) braced
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free = NR325::TCFree<CEntry>(mp_Free2, &g_Foreign); // W (not reported by 089697b9a0c8) a copy's other argument
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free = NR325::TCFree<CEntry>(mp_Free2); // W (round 326: a construction given a defaulted argument isn't empty) a copy of one annotated alike
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
	}
	// 2: of a collection of pointers only a stored pointer is an entry.
	void f_FromPointers()
	{
		mp_Free2.f_InsertLast(mp_ByKey.f_PopFirst()); // C
		mp_Free2.f_InsertLast(&mp_ByKey.f_First()); // W (not reported by 089697b9a0c8) not a stored pointer
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Free2' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
	}
	// 4: a C-variadic accessor gives nothing.
	void f_Variadic()
	{
		mp_Free2.f_InsertLast(mp_Pool.f_FindLike(0, &g_Foreign)); // W (not reported by 089697b9a0c8)
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Free2' is declared to hold entries of 'mp_Pool' (DMibAct{{.*}}
	}
	DMibActorEntries(Destroy) NR325::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR325::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) NR325::TCFree<CEntry> mp_Free2;
	DMibActorEntriesOf(mp_Pool) NR325::TCPointers<CEntry *> mp_ByKey;
};
