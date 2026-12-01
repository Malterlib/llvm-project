// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, U-C (the third engine audit): handing out an object that doesn't have its value yet is a read of
// it: a reference or pointer to it, or `this`, bound to a by-reference or pointer parameter, or captured by a closure
// that isn't spliced, while an annotated member of it hasn't been given its value, reports that member there.
#include "malterlib-actor-phase.h"
// Mechanism 3b: members read by calls during construction; whole objects bound by reference before construction.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
TCFuture<int> fg_Wait();
struct P { DMibStaticStorage int const *m_a = nullptr; DMibStaticStorage int const *m_p = nullptr; };
P fg_Id(P const &_p);
int fg_Read(P const &_p);
struct CCo
{
	CCo() : m_Future(f_Co()), m_p(&gc_X) {} // B f_Co reads m_p before it is given (no initial suspension) (the implicit object handed out, Assignment 17f item 5)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	TCFuture<int> f_Co() { fg_Need(m_p); co_await fg_Wait(); co_return 0; }
	TCFuture<int> m_Future;
	DMibStaticStorage int const *m_p = nullptr;
};
struct CNc
{
	CNc() : m_i(f_Read()), m_p(&gc_X) {} // B f_Read reads m_p before it is given (the implicit object handed out, Assignment 17f item 5)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	int f_Read() { fg_Need(m_p); return 0; }
	int m_i;
	DMibStaticStorage int const *m_p = nullptr;
};
struct CSub
{
	CSub() : m_a(fg_Id(m_b)), m_b{&gc_X, &gc_X} {} // B m_b bound by reference before it is constructed
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_a' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:21: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	P m_a;
	P m_b;
};
struct CSub2
{
	CSub2() : m_i(fg_Read(m_b)), m_b{&gc_X, &gc_X} {} // B
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_a' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:24: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	int m_i;
	P m_b;
};
void k1() { P s = fg_Id(s); fg_Need(s.m_p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_a' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:25: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
void k2() { int i = fg_Read(k2 == nullptr ? P{} : P{}); (void)i; } // ok
struct CLam
{
	CLam() : m_i([this] { fg_Need(m_p); return 0; }()), m_p(&gc_X) {} // B in-place lambda reads m_p early
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
	int m_i;
	DMibStaticStorage int const *m_p = nullptr;
};
struct CCoLam
{
	CCoLam() : m_Future([this]() -> TCFuture<int> { fg_Need(m_p); co_return 0; }()), m_p(&gc_X) {} // B
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
	TCFuture<int> m_Future;
	DMibStaticStorage int const *m_p = nullptr;
};
