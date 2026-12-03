// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 354, entries-of finding 2: every element of an aggregate collection
// is judged, written or not: the array filler, what is value-initialized,
// and the default member initializers they run, by the same routine as the
// written elements (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; };
extern CEntry g_Foreign;
struct CSlot { CEntry *m_p = &g_Foreign; };
struct CNullSlot { CEntry *m_p = nullptr; };
struct CPlainSlot { CEntry *m_p; };
template <typename T, typename t_CSlot>
struct TCAggIndex
{
	using value_type = T;
	t_CSlot m_Slots[2];
	T &f_Get(int _i);
	T const &f_Get(int _i) const;
};
template <typename T>
struct TCAggIndex1
{
	using value_type = T;
	CSlot m_Slot;
	T &f_Get(int _i);
	T const &f_Get(int _i) const;
};
struct CApp : CDistributedAppActor
{
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCAggIndex1<CEntry *> mp_Index1{}; // W: a field by its default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'mp_Index1' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it h{{.*}}
	DMibActorEntriesOf(mp_Pool) TCAggIndex<CEntry *, CSlot> mp_Index{}; // W (not reported by 26f5f16ff3ef): the array filler runs the default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it he{{.*}}
	DMibActorEntriesOf(mp_Pool) TCAggIndex<CEntry *, CSlot> mp_IndexB{{{&g_Foreign}}}; // W: written
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'mp_IndexB' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it h{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: 'mp_IndexB' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it h{{.*}}
	DMibActorEntriesOf(mp_Pool) TCAggIndex<CEntry *, CSlot> mp_IndexC{{{nullptr}}}; // W (not reported by 26f5f16ff3ef): the second element by the filler
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'mp_IndexC' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it h{{.*}}
	DMibActorEntriesOf(mp_Pool) TCAggIndex<CEntry *, CNullSlot> mp_IndexNull{}; // C: a filler of null-initialized slots
	DMibActorEntriesOf(mp_Pool) TCAggIndex<CEntry *, CNullSlot> mp_IndexNullC{{{nullptr}}}; // C: one written null, the filler null
	DMibActorEntriesOf(mp_Pool) TCAggIndex<CEntry *, CPlainSlot> mp_IndexValue{}; // C: value-initialized slots
};
