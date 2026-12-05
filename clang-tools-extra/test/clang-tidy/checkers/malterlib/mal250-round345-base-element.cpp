// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib.RemovingMethods: 'f_RemoveRef'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib.RemovingMethods: 'f_RemoveRef'}}" -- -I %S/Inputs

// Round 345, entries-of findings 1 and 2: an argument given by reference or
// pointer whose own type is related to the element type by inheritance in
// either direction (the element type, derived from it, a base of it) may be
// an element and must be a proven entry, by the one test of the verification
// and the credit's canGiveBack; a field of a braced aggregate collection is
// judged by the field's declared type (lines marked // W must warn in one of
// the checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
TCFuture<int> fg_Suspend();
struct CPlainBase { int m_X = 0; };
struct CEntry : CPlainBase { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
struct CKey { int m_Values[2] = {}; };
inline CEntry g_Foreign;
namespace NR345
{
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		TCFree();
		using value_type = T;
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		T const *f_GetFirst() const;
		void f_InsertAfterRef(T *_pAnchor, CPlainBase &_New);
		void f_InsertAfterConst(T *_pAnchor, CPlainBase const &_New);
		void f_RemoveRef(CPlainBase &_Entry);
		T *f_Find(CKey const &_Key);
		T *f_Find(CKey const &_Key) const;
	};
	template <typename T> struct DMibIntrusiveCollection TCBaseRef { using value_type = T; CPlainBase &m_rFirst; T *f_GetFirst() { return fg_ModelResult<T *>(*this); } T const *f_GetFirst() const; };
	template <typename T> struct DMibIntrusiveCollection TCRef { using value_type = T; T &m_rFirst; T *f_GetFirst() { return fg_ModelResult<T *>(*this); } T const *f_GetFirst() const; };
}
struct CApp : CDistributedAppActor
{
	CApp()
		: mp_BaseRef{g_Foreign} // W a base-reference field bound to a foreign element
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: 'mp_BaseRef' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it {{.*}}
		, mp_Ref{*mp_Pool.f_GetFirst()} // C (reported by 9a278adf2dd9): a reference field bound to a proven entry
	{
	}
	void f_Verify()
	{
		CEntry *pAnchor = mp_Pool.f_GetFirst();
		CEntry Local;
		CPlainBase &rLocal = Local;
		mp_Free.f_InsertAfterRef(pAnchor, rLocal); // W (not reported by 9a278adf2dd9) a reference to a base bound to a local entry
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:37: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_Free.f_InsertAfterConst(pAnchor, rLocal); // W (not reported by 9a278adf2dd9) by reference to const
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:39: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_Free.f_RemoveRef(rLocal); // W (not reported by 9a278adf2dd9) a removal
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:23: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_Free.f_InsertAfterRef(pAnchor, Local); // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:37: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_Free.f_Find(CKey{}); // C an unrelated key
	}
	TCFuture<int> f_Use()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Free.f_Find(CKey{});
		co_await fg_Suspend();
		co_return p->m_Value; // C a key gives nothing back
	}
	TCFuture<int> f_Unguarded()
	{
		CEntry *p = mp_Free.f_Find(CKey{});
		co_await fg_Suspend();
		co_return p->m_Value; // W no guard
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension; 'mp_Pool' loses entr{{.*}}
	}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR345::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) NR345::TCBaseRef<CEntry> mp_BaseRef;
	DMibActorEntriesOf(mp_Pool) NR345::TCRef<CEntry> mp_Ref;
};
