// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference,malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 328, stable finding 1: an explicit object parameter declared as the
// actor's class or any base of it stands for the actor as before
// (coroutine-reference-parameter is silent on it); the fixed path is judged
// from the coroutine's class down to the member, so a member of a non-actor
// base isn't credited (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR328 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CPlainBase
{
	DMibSetInConstructor NR328::TCVector<int> mp_Kept;
};
struct CApp : CPhaseActor, CPlainBase
{
	TCFuture<int> f_ExplicitBase(this CPlainBase &_Self) // C the actor's object
	{
		int const *p = &_Self.mp_Kept[0];
		co_await fg_Suspend();
		co_return *p; // W (not reported by f96f1eb2df4c) like `&mp_Kept[0]` through `this`
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_ExplicitActor(this CApp &_Self)
	{
		int const *p = &_Self.mp_Own[0];
		co_await fg_Suspend();
		co_return *p; // C the actor
	}
	DMibSetInConstructor NR328::TCVector<int> mp_Own;
};
