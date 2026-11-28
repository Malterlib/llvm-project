// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 327, stable findings 1 and 2: a member inherited from a base is on a
// fixed path only when that base is an actor class (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR327 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
// 1: a base with a const member, so not assignable, but movable by default.
struct CBaseWithConst
{
	int const m_Id = 0;
	DMibSetInConstructor NR327::TCVector<int> mp_Kept;
};
// 2: a base whose assignment is defaulted out of line.
struct CBaseOutOfLine
{
	CBaseOutOfLine &operator = (CBaseOutOfLine const &);
	DMibSetInConstructor NR327::TCVector<int> mp_Other;
};
inline CBaseOutOfLine &CBaseOutOfLine::operator = (CBaseOutOfLine const &) = default;
struct CActorBases : CPhaseActor, CBaseWithConst, CBaseOutOfLine
{
	TCFuture<int> f_Bases()
	{
		int const *p = &mp_Kept[0];
		int const *q = &mp_Other[0];
		int const *r = &mp_Own[0];
		co_await fg_Suspend();
		co_return *p + *q + *r; // W for p and q (not reported by e4550d16414b), C for r, the actor's own
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:19: warning: 'q' refers into the data of the actor and is used after a su{{.*}}
	}
	DMibSetInConstructor NR327::TCVector<int> mp_Own;
};
// A member inherited from an actor class base is fixed.
struct CActorBase : CPhaseActor
{
	DMibSetInConstructor NR327::TCVector<int> mp_Base;
};
struct CDerivedActor : CActorBase
{
	TCFuture<int> f_FromActorBase()
	{
		int const *p = &mp_Base[0];
		co_await fg_Suspend();
		co_return *p; // C
	}
};
