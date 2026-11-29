// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 357, entries-of finding 2: reading annotated slots through a glvalue
// conditional is a load of each arm (list B's `c ? a : b` with both
// proven), not a view of a slot; written through, it is still reported
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; };
DMibStaticStorage inline int const *g_pA = nullptr;
DMibStaticStorage inline int const *g_pB = nullptr;
namespace NR357C { template <typename T> struct TCIndex { using value_type = T *; T *&operator [] (int); T *const &operator [] (int) const; }; }
struct CApp : CPhaseActor
{
	int f_Test(bool _b, CEntry *_pForeign)
	{
		CEntry *p = _b ? m_pCurrent : m_pOther; // C (reported by 37a5e3e01ef3): two annotated slots read
		int const *q = _b ? g_pA : g_pB; // C (reported by 37a5e3e01ef3): two static slots read
		m_pCurrent = _b ? m_pCurrent : m_pOther; // C (reported by 37a5e3e01ef3): assigned from two annotated slots
		m_pCurrent = _b ? mp_Index[3] : mp_Index[4]; // C (reported by 37a5e3e01ef3): assigned from two slots of an annotated collection
		(_b ? m_pCurrent : m_pOther) = _pForeign; // W: a conditional written through
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:4: warning: 'm_pOther' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here wh{{.*}}
		return p->m_Value + *q;
	}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pOther = nullptr;
	DMibActorEntriesOf(mp_Pool) NR357C::TCIndex<CEntry> mp_Index;
};
