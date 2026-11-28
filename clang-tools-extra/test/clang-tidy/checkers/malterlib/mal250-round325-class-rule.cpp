// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 325, the class rule of B: a class that declares a DMibActorEntriesOf
// member has each copy and move constructor and assignment deleted or
// user-provided (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; };
namespace NR325 { template <typename T> struct TCPool { T *f_GetFirst(); }; }
struct CImplicit // W
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'CImplicit' declares 'm_pEntry', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its copy constructor has no body{{.*}}
{
	DMibActorEntries(Destroy) NR325::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pEntry = nullptr;
};
struct CDefaulted
{
	CDefaulted() = default;
	CDefaulted(CDefaulted const &) = delete;
	CDefaulted(CDefaulted &&) = delete;
	CDefaulted &operator = (CDefaulted const &) = default; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'CDefaulted' declares 'm_pEntry', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its copy assignment has no body{{.*}}
	CDefaulted &operator = (CDefaulted &&) = delete;
	DMibActorEntries(Destroy) NR325::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pEntry = nullptr;
};
struct COutOfLine
{
	COutOfLine() = default;
	COutOfLine(COutOfLine const &) = delete;
	COutOfLine(COutOfLine &&);
	COutOfLine &operator = (COutOfLine const &) = delete;
	COutOfLine &operator = (COutOfLine &&) = delete;
	DMibActorEntries(Destroy) NR325::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pEntry = nullptr;
};
inline COutOfLine::COutOfLine(COutOfLine &&) = default; // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'COutOfLine' declares 'm_pEntry', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its move constructor has no body{{.*}}
struct CWritten // C deleted or user-provided
{
	CWritten() = default;
	CWritten(CWritten const &_Other) : m_pEntry(nullptr) { (void)_Other; }
	CWritten(CWritten &&) = delete;
	CWritten &operator = (CWritten const &) = delete;
	CWritten &operator = (CWritten &&_Other) { (void)_Other; m_pEntry = nullptr; return *this; }
	DMibActorEntries(Destroy) NR325::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pEntry = nullptr;
};
struct CActorHolds : CPhaseActor // C an actor isn't copyable
{
	DMibActorEntries(Destroy) NR325::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pEntry = nullptr;
};
