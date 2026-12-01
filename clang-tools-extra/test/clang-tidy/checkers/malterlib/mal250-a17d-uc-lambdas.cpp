// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, U-C (the third engine audit): handing out an object that doesn't have its value yet is a read of
// it: a reference or pointer to it, or `this`, bound to a by-reference or pointer parameter, or captured by a closure
// that isn't spliced, while an annotated member of it hasn't been given its value, reports that member there.
#include "malterlib-actor-phase.h"
// Mechanism 3c: reads during construction through lambdas, coroutine lambdas and references.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
TCFuture<int> fg_Wait();
template <typename F> int fg_Call(F &&_f) { return _f(); }
int fg_CallFn(NMib::NFunction::TCFunction<int ()> _f);
int fg_ReadRef(int const *const &_p);
struct P { DMibStaticStorage int const *m_a = nullptr; DMibStaticStorage int const *m_p = nullptr; };
struct P2 { P2(); P2(P2 const &); DMibStaticStorage int const *m_p = nullptr; };
struct CCoLam
{
	CCoLam() : m_Future([this]() -> TCFuture<int> { fg_Need(m_p); co_return 0; }()), m_p(&gc_X) {} // B (old reports)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	TCFuture<int> m_Future;
	DMibStaticStorage int const *m_p = nullptr;
};
struct CCoLam2
{
	CCoLam2() : m_Future([&]() -> TCFuture<int> { fg_Need(m_p); co_await fg_Wait(); co_return 0; }()), m_p(&gc_X) {} // B
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	TCFuture<int> m_Future;
	DMibStaticStorage int const *m_p = nullptr;
};
struct CCoLam3
{
	CCoLam3() : m_Future([p = m_p]() -> TCFuture<int> { fg_Need(p); co_return 0; }()), m_p(&gc_X) {} // B init-capture copies m_p early
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	TCFuture<int> m_Future;
	DMibStaticStorage int const *m_p = nullptr;
};
struct CLamCall
{
	CLamCall() : m_i(fg_Call([this] { fg_Need(m_p); return 0; })), m_p(&gc_X) {} // B lambda run by fg_Call before m_p is given
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	int m_i;
	DMibStaticStorage int const *m_p = nullptr;
};
struct CLamFn
{
	CLamFn() : m_i(fg_CallFn([this] { fg_Need(m_p); return 0; })), m_p(&gc_X) {} // B
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	int m_i;
	DMibStaticStorage int const *m_p = nullptr;
};
struct CRefArg
{
	CRefArg() : m_i(fg_ReadRef(m_p)), m_p(&gc_X) {} // B m_p bound by reference before it is given
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	int m_i;
	DMibStaticStorage int const *m_p = nullptr;
};
struct CNonTrivial
{
	CNonTrivial() : m_a(m_b), m_b() {} // B a non-trivial copy of a later member
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	P2 m_a;
	P2 m_b;
};
void l1() { auto f = [&]() -> TCFuture<int> { DMibStaticStorage int const *p; fg_Need(p); co_return 0; }; (void)f; } // B (declaration also)
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is given no value, so it hold{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
