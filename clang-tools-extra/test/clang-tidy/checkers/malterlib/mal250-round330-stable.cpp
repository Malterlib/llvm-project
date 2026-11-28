// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 330, stable finding 3: declaredGiven accepts the explicit object as
// the actor's object, by the one helper of stabilityIn (lines marked // W
// must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR330 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CApp : CPhaseActor
{
	DMibReturnsPart(mp_Fixed) int const *f_Part() const;
	TCFuture<int> f_Explicit(this CApp &_Self)
	{
		int const *p = _Self.f_Part();
		co_await fg_Suspend();
		co_return *p; // C (reported by c921b064707b)
	}
	TCFuture<int> f_This()
	{
		int const *p = f_Part();
		co_await fg_Suspend();
		co_return *p; // C
	}
	DMibSetInConstructor NR330::TCVector<int> mp_Fixed;
};
