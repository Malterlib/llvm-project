// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 41, the members that never change (CONTRACTS.md §2.1, §2.2; SOLVER.md §9j): the premises: constructors
// acting on another object, a coroutine.
#include "malterlib-concurrency.h"
TCFuture<int> fg_Wait();
struct CHold { DMibSetInConstructor int m_S = 0; int m_Other = 0; };
struct CActorG : CActor
{
	CHold m_Hold;
	int m_Plain = 0;
	CActorG() {}
	TCFuture<int> f_S1() { int const *p = &m_Hold.m_S; co_await fg_Wait(); co_return *p; } // annotated, holder not fixed
	TCFuture<int> f_S1b() { int const *p = &m_Hold.m_Other; co_await fg_Wait(); co_return *p; } // not annotated
	TCFuture<int> f_S1c() { int const *p = &m_Plain; co_await fg_Wait(); co_return *p; } // plain member
	TCFuture<int> f_S1d() { int const &r = m_Hold.m_S; co_await fg_Wait(); co_return r; } // by reference
};
struct CActorH : CActor
{
	CHold m_Hold;
	CActorH() {}
	CActorH &operator = (CActorH const &) = delete;
	TCFuture<int> f_S1() { int const *p = &m_Hold.m_S; co_await fg_Wait(); co_return *p; } // the actor not replaceable, holder plain
};
