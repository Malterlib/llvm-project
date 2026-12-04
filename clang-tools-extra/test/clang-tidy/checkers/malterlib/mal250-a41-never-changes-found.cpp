// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 41, the members that never change: what the engine differential of lit and the probes found (SOLVER.md
// §9j). A member a pointer to data member names on it is a part of it; a default argument defaulted to it is judged
// where it is written; a handle compared by a free or member operator reads, also as the right operand; a member of an
// anonymous struct is named on the object a constructor makes; a generic lambda's call operator is a body of its own.
#include "malterlib-concurrency.h"
struct CPair { int m_A = 0; int m_B = 0; };
template <typename T> struct TCVector
{
	struct CIterator { T &operator * () const; bool operator != (CIterator const &) const; CIterator &operator ++ (); };
	struct CConstIterator { T const &operator * () const; bool operator != (CConstIterator const &) const; CConstIterator &operator ++ (); };
	CIterator begin();
	CIterator end();
	CConstIterator begin() const;
	CConstIterator end() const;
};
struct CApp : CActor
{
	CApp() { m_Anonymous = 1; } // C a member of an anonymous struct, in the constructor
	DMibSetInConstructor CPair m_Pair;
	DMibSetInConstructor TCVector<int> m_Owned;
	struct { DMibSetInConstructor int m_Anonymous = 0; };
	void f_MemberPointer() { int CPair::*pm = &CPair::m_A; m_Pair.*pm = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:57: warning: 'm_Pair' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:57: warning: 'm_Pair' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	void f_MemberPointerThrough() { CPair *p = &m_Pair; int CPair::*pm = &CPair::m_A; p->*pm = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:84: warning: 'm_Pair' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:84: warning: 'm_Pair' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	void f_MemberPointerRead() { int CPair::*pm = &CPair::m_A; int i = m_Pair.*pm; (void)i; } // C
	void f_RangeFor() { for (int Value : m_Owned) (void)Value; } // C a declared owner's iterators, compared and stepped
	void f_RangeForWrite() { for (int &Value : m_Owned) Value = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:54: warning: 'm_Owned' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:54: warning: 'm_Owned' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	void f_Generic() { auto f = [&](auto x) { m_Pair.m_A = x; }; f(1); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:44: warning: 'm_Pair' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:44: warning: 'm_Pair' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
};
inline CApp *g_pApp;
void fg_Default(CPair &_Pair = g_pApp->m_Pair); // W a default argument by reference to non-const
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:32: warning: 'm_Pair' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:32: warning: 'm_Pair' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
void fg_DefaultConst(CPair const &_Pair = g_pApp->m_Pair); // C
