// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 344, static-storage finding 1: while an object is being initialized
// (round 342's allow-list), a call made on that object, or given that
// object, proves nothing by its result annotation, for DMibStaticStorage and
// DMibActorEntriesOf results alike; a call on a DIFFERENT object stays
// proven (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CX { int m_V = 0; };
inline CX g_X;
struct CBase { CBase(DMibStaticStorage CX const *_p); };
struct S;
DMibStaticStorage CX const *fg_Read(S const &_s);
struct S : CBase
{
	S() : CBase(&g_X), m_pA(f_Get()) {} // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but w{{.*}}
	S(int) : CBase(f_Get()) {} // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	S(char) : CBase(&g_X), m_pA(this->f_Get()) {} // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but w{{.*}}
	S(long) : CBase(&g_X), m_pA(fg_Read(*this)) {} // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but w{{.*}}
	S(S const &_Other) : CBase(&g_X), m_pA(_Other.f_Get()), m_pC(fg_Read(_Other)) {} // C another object
	DMibStaticStorage CX const *f_Get() const { return m_pB; }
	DMibStaticStorage CX const *m_pA = nullptr;
	DMibStaticStorage CX const *m_pB = &g_X;
	DMibStaticStorage CX const *m_pC = nullptr;
};
DMibStaticStorage CX const *fg_Read(S const &_s) { return _s.m_pB; }
struct SDefault
{
	DMibStaticStorage CX const *f_Get() const { return m_pB; }
	DMibStaticStorage CX const *m_pA = f_Get(); // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but w{{.*}}
	DMibStaticStorage CX const *m_pB = &g_X;
};
void fg_Local()
{
	struct L
	{
		DMibStaticStorage CX const *f_Get() const { return m_p; }
		DMibStaticStorage CX const *m_p = &g_X;
		DMibStaticStorage CX const *m_q = nullptr;
	};
	L V{.m_p = &g_X, .m_q = V.f_Get()}; // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_q' is declared to point to what has static storage duration (DMibStaticStorage), but wh{{.*}}
	L W{.m_p = &g_X, .m_q = V.f_Get()}; // C another object
	(void)W;
}
// The entries form alike.
struct CEntry { int m_Value = 0; };
namespace NR344 { template <typename T> struct TCPool { T *f_GetFirst(); T const *f_GetFirst() const; void f_Clear(); }; }
struct CApp : CPhaseActor
{
	CApp() : m_pInit(fp_First()) {} // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_pInit' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	CApp(CApp const &_Other) : m_pInit(_Other.fp_First()) {} // W as before: another actor's entries
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_pInit' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	DMibActorEntriesOf(mp_Pool) CEntry *fp_First() const;
	DMibActorEntries(Destroy) NR344::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pInit = nullptr;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pLate = fp_First(); // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_pLate' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
};
