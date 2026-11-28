// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Rounds 331 and 332, static-storage finding 1, entries-of finding 3: a
// declaration of pointer type declared DMibStaticStorage or
// DMibActorEntriesOf is given a value by the declaration alone: a local by
// an initializer, a non-static member by a default member initializer,
// whatever its constructors do, of a class template on each instantiation
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CDesc { int m_Value = 0; };
inline CDesc g_Desc;
void fg_Need(DMibStaticStorage CDesc const *_p);
struct CHolder
{
	CHolder() {}
	CHolder(int) : m_p(&g_Desc) {}
	DMibStaticStorage CDesc const *m_p; // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initializer{{.*}}
};
struct CDefaulted
{
	CDefaulted() = default;
	CDefaulted(int) : m_p(&g_Desc) {}
	DMibStaticStorage CDesc const *m_p; // W (not reported by e07b8e655b6f)
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initializer{{.*}}
};
template <typename T>
struct TCHolder
{
	TCHolder(int) {}
	DMibStaticStorage T m_p; // W (not reported by e07b8e655b6f) on the instantiation
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initializer{{.*}}
};
inline TCHolder<CDesc const *> g_Holder(1);
struct CDefault
{
	CDefault() {} // C the default member initializer
	DMibStaticStorage CDesc const *m_p = nullptr;
};
void fg_Use()
{
	DMibStaticStorage CDesc const *p; // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is given no value{{.*}}
	fg_Need(p);
	DMibStaticStorage CDesc const *pNull = nullptr; // C
	fg_Need(pNull);
}
struct CEntry { int m_Value = 0; };
namespace NR331 { template <typename T> struct TCPool { T *f_GetFirst(); }; }
struct CState : CPhaseActor
{
	CState() : mp_pCurrent(nullptr) {}
	DMibActorEntries(Destroy) NR331::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCurrent; // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_pCurrent' is declared to point to an entry (DMibActorEntriesOf), but has no default member initializer{{.*}}
};
