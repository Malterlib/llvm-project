// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 41, the members that never change (CONTRACTS.md §2.1, §2.2; SOLVER.md §9j): the stable credit of
// malterlib-coroutine-actor-reference (not part of the verification: unchanged by the engine), and replaceable holders
// on the path (§3.7).
#include "malterlib-concurrency.h"
TCFuture<int> fg_Wait();
template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; };
struct CHold { DMibSetInConstructor TCVector<int> m_S; TCVector<int> m_Other; };
struct CHoldFixed { DMibSetInConstructor TCVector<int> m_S; };
struct CActorG : CActor
{
	CHold m_Hold;
	DMibSetInConstructor CHold m_FixedHold;
	CHold const m_ConstHold;
	TCVector<int> m_Plain;
	DMibSetInConstructor mutable TCVector<int> m_Mutable;
	CActorG() {}
	TCFuture<int> f_S1() { int const *p = &m_Hold.m_S[0]; co_await fg_Wait(); co_return *p; } // W by text: holder not fixed
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:87: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:87: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	TCFuture<int> f_S2() { int const *p = &m_FixedHold.m_S[0]; co_await fg_Wait(); co_return *p; } // C
	TCFuture<int> f_S3() { int const *p = &m_ConstHold.m_S[0]; co_await fg_Wait(); co_return *p; } // C (const holder)
	TCFuture<int> f_S4() { int const *p = &m_Plain[0]; co_await fg_Wait(); co_return *p; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:84: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:84: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	TCFuture<int> f_S5() { int const *p = &m_Mutable[0]; co_await fg_Wait(); co_return *p; } // C by text (credited)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:86: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:86: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	TCFuture<int> f_S6() { int const *p = &m_Hold.m_Other[0]; co_await fg_Wait(); co_return *p; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:91: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:91: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
};
struct CReplaceable : CActor
{
	DMibSetInConstructor TCVector<int> m_S;
	CReplaceable() {}
	CReplaceable &operator = (CReplaceable const &);
	TCFuture<int> f_R1() { int const *p = &m_S[0]; co_await fg_Wait(); co_return *p; } // W by text? (the actor's own class replaceable)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:80: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:80: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
};
