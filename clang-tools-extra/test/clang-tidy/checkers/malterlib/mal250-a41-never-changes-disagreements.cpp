// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 41, the members that never change (CONTRACTS.md §2.1, §2.2; SOLVER.md §9j): the disagreements D1 (a const-
// removing cast of a member declared DMibSetInConstructor seen as const: the new engine reports where the trace of
// malterlib-cast-away-const reaches the member, a gain), D2 (a mutable member carrying the annotation: neither verified
// nor credited, as the old engine) and D3 (`co_return m_Set` in a non-const coroutine: reported by both engines, the
// promise takes it by non-const reference; a false positive both share).
#include "malterlib-concurrency.h"
using NMib::fg_Move;
inline int g_I;
TCFuture<int> fg_Wait();
template <typename T> T const &fg_AsConst(T &_t) { return _t; }
struct CActorD : CActor
{
	DMibSetInConstructor int m_Set = 0;
	DMibSetInConstructor mutable int m_MutableSet = 0;
	CActorD() {}
	void f_D1a() const { const_cast<int &>(m_Set) = 2; } // const member function, cast of the member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_D1b() const { const_cast<CActorD *>(this)->m_Set = 2; } // cast of this
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:23: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:23: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_D1c() { const_cast<int &>(fg_AsConst(m_Set)) = 2; } // made const and cast back
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:35: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:35: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_D1d() { const_cast<int &>(static_cast<int const &>(m_Set)) = 2; } // cast to const then back
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:17: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_D1e() const { int &r = const_cast<int &>(m_Set); r = 3; } // through a local
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:58: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_D2a() { m_MutableSet = 1; } // mutable, non-const function
	void f_D2b() const { m_MutableSet = 1; } // mutable, const function
	void f_D2c() const { int &r = m_MutableSet; r = 2; } // mutable view
	TCFuture<int> f_D3a() { co_return m_Set; } // co_return of the member
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:26: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:26: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	TCFuture<int> f_D3b() { co_return m_Set + 0; } // a prvalue
	TCFuture<int> f_D3c() { co_return int(m_Set); } // an explicit copy
	TCFuture<int> f_D3d() { int x = m_Set; co_return x; } // a local
	TCFuture<int> f_D3e() const { co_return m_Set; } // const coroutine
};
