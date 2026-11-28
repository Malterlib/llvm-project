// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 324: stable-members 1 and entries-of 1 on the credit side (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
namespace NR324
{
	template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; T *m_pData; };
	template <typename T> struct TCIntrusive { T *f_GetFirst(); T const *f_GetFirst() const; };
	template <typename K, typename V> struct TCMap { V *f_FindEqual(K const &); V const *f_FindEqual(K const &) const; V *f_GetFirst(); V const *f_GetFirst() const; };
}
// The two classes copied below, `[*this]` and `[Self]`, derive from the
// copyable test CActorInternal; the test CActor, like Malterlib's, isn't
// copyable (round 334).
struct CStable : CActorInternal
{
	// Stable 1: `this` of a lambda that captures `*this` names a copy.
	TCFuture<int> f_CopyThis()
	{
		CEntry const *p = nullptr;
		[*this, &p]() { p = &mp_Fixed[0]; }();
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_OwnThis()
	{
		CEntry const *p = nullptr;
		[this, &p]() { p = &mp_Fixed[0]; }();
		co_await fg_Suspend();
		co_return p->m_Value; // C the actor's own, which never changes
	}
	// Entries-of 1: a result declared an entry of a member that never changes
	// is stable only of a declared owner.
	DMibActorEntriesOf(mp_List) CEntry const *fp_First() const;
	DMibActorEntriesOf(mp_Map) CEntry const *fp_FirstMapped() const;
	TCFuture<int> f_Intrusive()
	{
		CEntry const *p = fp_First();
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Mapped()
	{
		CEntry const *p = fp_FirstMapped();
		co_await fg_Suspend();
		co_return p->m_Value; // W as the lookup written at the call, by mp_Map's entries rules
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	NR324::TCVector<CEntry> const mp_Fixed;
	DMibSetInConstructor DMibActorEntries(Destroy) NR324::TCIntrusive<CEntry> mp_List;
	DMibSetInConstructor DMibActorEntries(Destroy) NR324::TCMap<int, CEntry> mp_Map;
};
// Stable 1: a by-copy capture of the explicit object parameter is a copy.
struct CSelf : CActorInternal
{
	TCFuture<int> f_CopySelf(this CSelf &Self)
	{
		CEntry const *p = nullptr;
		[Self, &p]() { p = &Self.mp_Fixed[0]; }();
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_OwnSelf(this CSelf &Self)
	{
		CEntry const *p = &Self.mp_Fixed[0];
		co_await fg_Suspend();
		co_return p->m_Value; // C
	}
	NR324::TCVector<CEntry> const mp_Fixed;
};
