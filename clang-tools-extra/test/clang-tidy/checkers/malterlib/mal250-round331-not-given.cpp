// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 331, static-storage finding 1: a declaration of pointer type
// declared DMibStaticStorage or DMibActorEntriesOf is given a value (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CDesc { int m_Value = 0; };
inline CDesc g_Desc;
void fg_Need(DMibStaticStorage CDesc const *_p);
struct CHolder
{
	CHolder() {} // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but this constructor doesn't give it a value{{.*}}
	CHolder(int) : m_p(&g_Desc) {} // C
	CHolder(char) : CHolder(1) {} // C delegating
	DMibStaticStorage CDesc const *m_p;
};
struct CNone
{
	DMibStaticStorage CDesc const *m_p; // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but 'CNone' has no constructor that gives it a value{{.*}}
};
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
	CState() {} // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_pCurrent' is declared to point to an entry (DMibActorEntriesOf), but this constructor doesn't give it a value{{.*}}
	DMibActorEntries(Destroy) NR331::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCurrent;
};
