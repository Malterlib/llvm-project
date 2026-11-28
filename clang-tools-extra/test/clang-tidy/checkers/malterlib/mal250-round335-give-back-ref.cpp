// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 335, entries-of finding 1: "this argument can't give anything back"
// and "this class is a plain key" are one test; a callable given to an
// accessor can give back whatever it returns (the F const & form) (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
TCFuture<int> fg_Suspend();
namespace NT
{
	template <class E> struct TCLinkedList { using value_type = E; E *f_GetFirst(); };
	template <class E> struct TCIndex
	{
		using value_type = E *;
		template <class F> E *f_GetOr(int _Key, F _fDefault) const;
		template <class F> E *f_GetOrRef(int _Key, F const &_fDefault) const;
		template <class F> E *f_GetOrNonConst(int _Key, F _fDefault);
		template <class F> E *f_GetOrNonConst(int _Key, F _fDefault) const;
	};
}
struct COther : CDistributedAppActor
{
	DMibActorEntries(Owner) TCMap<CStr, CEntry> mp_Items;
};
inline COther *g_pOther;
struct CA : CDistributedAppActor
{
	DMibActorEntries(Destroy) NT::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NT::TCIndex<CEntry> mp_Index;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCurrent = nullptr;
	void f_Set()
	{
		mp_pCurrent = mp_Index.f_GetOrRef(1, [] { return g_pOther->mp_Items.f_FindEqual("A"); }); // W (not reported by 023bd083b264)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
		mp_pCurrent = mp_Index.f_GetOrNonConst(1, [] { return g_pOther->mp_Items.f_FindEqual("A"); }); // W (what it gives not reported by 023bd083b264)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:45: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is give{{.*}}
	}
};
