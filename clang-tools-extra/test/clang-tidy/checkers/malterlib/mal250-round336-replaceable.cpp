// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 336, stable finding 1: a class is replaceable when any of its copy
// assignment, move assignment and move constructor is declared and not
// deleted, with or without a body; no exemption for a user-written one (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR336 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
// Declared, defaulted in another translation unit.
struct CDeclaredOnly
{
	CDeclaredOnly();
	CDeclaredOnly &operator = (CDeclaredOnly const &);
	DMibSetInConstructor NR336::TCVector<int> mp_A;
};
// A class template defaulted out of line, its operator not instantiated.
template <typename T>
struct TCDefaulted
{
	TCDefaulted();
	TCDefaulted &operator = (TCDefaulted const &);
	DMibSetInConstructor NR336::TCVector<T> mp_B;
};
template <typename T>
TCDefaulted<T> &TCDefaulted<T>::operator = (TCDefaulted const &) = default;
// The same, its operator instantiated.
template <typename T>
struct TCUsed
{
	TCUsed();
	TCUsed &operator = (TCUsed const &);
	DMibSetInConstructor NR336::TCVector<T> mp_C;
};
template <typename T>
TCUsed<T> &TCUsed<T>::operator = (TCUsed const &) = default;
// Move constructors: with a body, defaulted, deleted.
struct CMoveBody
{
	CMoveBody();
	CMoveBody(CMoveBody &&) {}
	CMoveBody &operator = (CMoveBody const &) = delete;
	DMibSetInConstructor NR336::TCVector<int> mp_D;
};
struct CMoveDefaulted
{
	CMoveDefaulted();
	CMoveDefaulted(CMoveDefaulted &&) = default;
	CMoveDefaulted &operator = (CMoveDefaulted const &) = delete;
	DMibSetInConstructor NR336::TCVector<int> mp_E;
};
struct CMoveDeleted
{
	CMoveDeleted();
	CMoveDeleted(CMoveDeleted &&) = delete;
	CMoveDeleted &operator = (CMoveDeleted const &) = delete;
	DMibSetInConstructor NR336::TCVector<int> mp_F;
};
struct CApp : CPhaseActor, CDeclaredOnly, TCDefaulted<int>, TCUsed<int>, CMoveBody, CMoveDefaulted, CMoveDeleted
{
	void f_Use(TCUsed<int> const &_Other) { static_cast<TCUsed<int> &>(*this) = _Other; }
	TCFuture<int> f_Hold()
	{
		int const *pA = &mp_A[0];
		int const *pB = &mp_B[0];
		int const *pC = &mp_C[0];
		int const *pD = &mp_D[0];
		int const *pE = &mp_E[0];
		int const *pF = &mp_F[0];
		co_await fg_Suspend();
		co_return *pA + *pB + *pC + *pD + *pE + *pF; // W pA, pB, pD (not reported by 2548c50cbdb0), pC, pE; C pF
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pA' refers into the data of the actor and is used after a suspension, during which other {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:20: warning: 'pB' refers into the data of the actor and is used after a suspension, during which other {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:26: warning: 'pC' refers into the data of the actor and is used after a suspension, during which other {{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:32: warning: 'pD' refers into the data of the actor and is used after a suspension, during which other {{.*}}
// CHECK-MESSAGES: :[[@LINE-5]]:38: warning: 'pE' refers into the data of the actor and is used after a suspension, during which other {{.*}}
	}
};
