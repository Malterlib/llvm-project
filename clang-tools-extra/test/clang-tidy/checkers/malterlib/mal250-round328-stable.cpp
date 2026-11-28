// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference,malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 328, stable finding 1: an explicit object parameter stands for the
// actor only when its declared class is an actor class; declared as another
// base it is an ordinary parameter, judged as one by
// coroutine-reference-parameter, and its members aren't credited (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR328 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CPlainBase
{
	DMibSetInConstructor NR328::TCVector<int> mp_Kept;
};
struct CApp : CPhaseActor, CPlainBase
{
	TCFuture<int> f_ExplicitBase(this CPlainBase &_Self) // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: TCFuture coroutine 'f_ExplicitBase' is a member function of actor 'CApp' and takes 'CPlainBase &'{{.*}}
	{
		int const *p = &_Self.mp_Kept[0];
		co_await fg_Suspend();
		co_return *p; // C here: not the actor's object, so not its data
	}
	TCFuture<int> f_ExplicitActor(this CApp &_Self)
	{
		int const *p = &_Self.mp_Own[0];
		co_await fg_Suspend();
		co_return *p; // C the actor
	}
	DMibSetInConstructor NR328::TCVector<int> mp_Own;
};
