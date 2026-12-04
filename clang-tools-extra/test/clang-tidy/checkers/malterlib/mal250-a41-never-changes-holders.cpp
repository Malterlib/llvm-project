// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 41, the members that never change (CONTRACTS.md §2.1, §2.2; SOLVER.md §9j): the holder report
// (FixedHolder) and the parts of a member by containment.
#include "malterlib-concurrency.h"
using NMib::fg_Move;
inline int g_I;
inline int g_J;
TCFuture<int> fg_Wait();
template <typename T> void fg_Swap(T &_A, T &_B);
template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; };
struct CHold { DMibSetInConstructor int m_S = 0; int m_Other = 0; };
struct CHoldConst { int const m_C = 0; };
struct CActorE : CActor
{
	CHold m_Hold;
	DMibSetInConstructor CHold m_FixedHold;
	CHoldConst const m_ConstHold;
	DMibSetInConstructor int &m_rRef;
	DMibSetInConstructor mutable TCVector<int> m_MutableVec;
	DMibSetInConstructor TCVector<int> m_Vec;
	CActorE() : m_rRef(g_I) {}
	void f_E1() { m_Hold = CHold{}; } // the holder replaced by its defaulted assignment: FixedHolder (W)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:16: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:16: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_E2(CHold &_Other) { fg_Swap(m_Hold, _Other); } // swapped: FixedHolder (W)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:29: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:29: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_E3() { m_Hold.m_Other = 1; } // another member of the holder (C)
	void f_E4() { m_Hold.m_S = 1; } // the member on a holder that isn't fixed (W)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:16: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:16: warning: 'm_S' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_E5() { m_rRef = 2; } // a reference member: writes what it refers to (?)
	void f_E6() { m_FixedHold.m_Other = 1; } // a part of an annotated member (W)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:16: warning: 'm_FixedHold' is declared to change only while its object is made (DMibSetInConstructor), {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:16: warning: 'm_FixedHold' is declared to change only while its object is made (DMibSetInConstructor), {{.*}}
	TCFuture<int> f_S1() { int const *p = &m_Hold.m_S; co_await fg_Wait(); co_return *p; } // not fixed: not stable (W)
	TCFuture<int> f_S2() { int const *p = &m_FixedHold.m_S; co_await fg_Wait(); co_return *p; } // fixed: stable (C)
	TCFuture<int> f_S3() { int const *p = &m_ConstHold.m_C; co_await fg_Wait(); co_return *p; } // a const... (int const member? m_C of a const holder, C)
	TCFuture<int> f_S4() { int const *p = &m_rRef; co_await fg_Wait(); co_return *p; } // a reference member annotated: stable? (?)
	TCFuture<int> f_S5() { int const *p = &m_MutableVec[0]; co_await fg_Wait(); co_return *p; } // mutable annotated: stable? (?)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:89: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:89: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	TCFuture<int> f_S6() { int const *p = &m_Vec[0]; co_await fg_Wait(); co_return *p; } // (C)
};
struct CActorF : CActor
{
	DMibSetInConstructor int m_Set = 0;
	CActorF() = default;
	CActorF(int _I) : m_Set(_I) { auto f = [this] { m_Set = 2; }; f(); } // a lambda held in a local and called in the constructor (?)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:50: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:50: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	CActorF(long) { auto f = [this] { return [this] { m_Set = 3; }; }; f()(); } // a lambda returned and called there (?)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:52: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:52: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	TCFuture<int> f_Co() { co_await fg_Wait(); co_return 0; }
	CActorF(char) { [this]() -> TCFuture<int> { co_await fg_Wait(); m_Set = 4; co_return 0; }(); } // a coroutine lambda in the constructor (W)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:66: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:66: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
};
