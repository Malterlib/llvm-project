// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 42, fix list 11 (reviews/audit-sixth-1, its a1.cpp line 44 and a2.cpp), the members that never change
// (SOLVER.md §9j): a default member initializer that changes the member or lets a view of it leave, used by
// user-declared constructors, is reported ONCE, where it is written ("in the initializer of"), not at each constructor
// that runs it; a NOLINT on the initializer's line silences it. A constructor that initializes the member itself
// doesn't run the default member initializer. // W wrong, // C correct code.
#include "malterlib-concurrency.h"
inline int g_I;
inline int *g_pI;
int *fg_Id(int &);
struct CFunc { template <typename F> CFunc(F &&); void operator()(); };
struct CActorU1 : CActor
{
	DMibSetInConstructor int m_Set = 0;
	int *m_pView = &m_Set; // W a view kept in a member
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:17: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:17: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	int *m_pCall = fg_Id(m_Set); // W given by non-const reference
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:17: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:17: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	int m_Copy = (g_pI = &m_Set, 0); // W a view stored in a global
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:16: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:23: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	CFunc m_f = [this] { m_Set = 1; }; // W a lambda kept that changes it later
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:23: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	int m_Side = (m_Set = 4); // C a write while the object is made
	int const *m_pcView = &m_Set; // C a const view
	CActorU1() {}
	CActorU1(int) {}
	CActorU1(char) : m_pView(nullptr), m_pCall(nullptr) {}
};
struct CActorU2 : CActor
{
	DMibSetInConstructor int m_Set = 0;
	int *m_pView = &m_Set; // NOLINT
	int *m_pOther = &m_Set; // NOLINT(malterlib-actor-phase)
	CActorU2() {}
	CActorU2(int) {}
};
struct CActorU3 : CActor
{
	DMibSetInConstructor int m_Set = 0;
	// NOLINTNEXTLINE(malterlib-actor-phase)
	int *m_pView = &m_Set;
	CActorU3() {}
};
template <typename T>
struct TCActorU4 : CActor
{
	DMibSetInConstructor T m_Set{};
	T *m_pView = &m_Set; // W in a class template, instantiated
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:15: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:15: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	TCActorU4() {}
	TCActorU4(int) {}
};
inline void fg_UseU4() { TCActorU4<int> A; TCActorU4<int> B(1); (void)A; (void)B; }
