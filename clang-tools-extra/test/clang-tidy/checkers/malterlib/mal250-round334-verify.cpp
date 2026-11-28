// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 334, stable finding 3, static-storage finding 2, entries-of finding
// 2 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_Link; };
struct CDesc { int m_Value = 0; };
inline CEntry g_Foreign;
namespace NR334
{
	template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; };
	template <typename T> struct TCLinkedList { T *f_GetFirst(); };
	template <typename T> struct DMibIntrusiveCollection TCSeeded { TCSeeded(T *_pFirst = &g_Foreign); T *f_GetFirst(); };
}

// Stable 3: a default argument is judged where written, as the argument.
struct CApp : CPhaseActor
{
	DMibSetInConstructor NR334::TCVector<int> mp_Fixed;
};
inline CApp *g_pApp;
void fg_Clear(NR334::TCVector<int> &_Values = g_pApp->mp_Fixed); // W (not reported by 026fb01c1dce)
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
void fg_Point(int *_pValue = &g_pApp->mp_Fixed[0]); // W (not reported by 026fb01c1dce)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
void fg_Read(NR334::TCVector<int> const &_Values = g_pApp->mp_Fixed); // C
void fg_Uses() { fg_Clear(); fg_Point(); fg_Read(); }

// Static 2: before its value by the object path and in a base initializer.
struct CBase { CBase(CDesc const *_p); };
struct CA : CBase
{
	CA() : CBase(m_pLater), m_pA((*this).m_pB) {} // W (not reported by 026fb01c1dce) m_pA; CBase takes nothing annotated
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but w{{.*}}
	DMibStaticStorage CDesc const *m_pA = nullptr;
	DMibStaticStorage CDesc const *m_pB = nullptr;
	DMibStaticStorage CDesc const *m_pC = (*this).m_pD; // W (not reported by 026fb01c1dce)
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_pC' is declared to point to what has static storage duration (DMibStaticStorage), but w{{.*}}
	DMibStaticStorage CDesc const *m_pD = nullptr;
	DMibStaticStorage CDesc const *m_pLater = nullptr;
};
void fg_Need(DMibStaticStorage CDesc const *_p);
struct CTakes { CTakes(DMibStaticStorage CDesc const *_p); };
struct CB : CTakes
{
	CB() : CTakes(m_pLater) {} // W (not reported by 026fb01c1dce) a base before every member
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	DMibStaticStorage CDesc const *m_pLater = nullptr;
};

// Entries 2: an implicit construction of an annotated collection member.
struct CImplicit : CPhaseActor
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
{
	DMibActorEntries(Destroy) NR334::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR334::TCSeeded<CEntry> mp_Free; // W (not reported by 026fb01c1dce) by the implicit constructor
};
inline CImplicit *g_pImplicit = new CImplicit;
struct COmitted : CPhaseActor
{
	COmitted() {} // W (not reported by 026fb01c1dce) omitting it
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
	DMibActorEntries(Destroy) NR334::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR334::TCSeeded<CEntry> mp_Free;
};
struct CWritten : CPhaseActor
{
	CWritten() : mp_Free() {} // W written
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
	DMibActorEntries(Destroy) NR334::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR334::TCSeeded<CEntry> mp_Free;
};
