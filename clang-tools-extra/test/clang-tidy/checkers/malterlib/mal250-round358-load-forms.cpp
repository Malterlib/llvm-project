// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 358, stable-members finding 2: the stability credit takes the value
// of a pointer LOAD from the shared tracked-local routine in every form it
// handles: each arm of a conditional, the last of a comma, a local
// reference to a pointer local (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
bool fg_Cond();
namespace NR358L { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CApp : CPhaseActor
{
	TCFuture<int> f_Conditional()
	{
		int const *p = &mp_FV[0];
		int const *r = &mp_FV[1];
		int const *q = fg_Cond() ? r : p;
		co_await fg_Suspend();
		co_return *q; // C (reported by f9e5b751093e): a conditional over two locals
	}
	TCFuture<int> f_Comma()
	{
		int const *p = &mp_FV[0];
		int const *q = (fg_Cond(), p);
		co_await fg_Suspend();
		co_return *q; // C (reported by f9e5b751093e): the last of a comma
	}
	TCFuture<int> f_ReferenceToConditional()
	{
		int const *p = &mp_FV[0];
		int const *r = &mp_FV[1];
		int const &x = *(fg_Cond() ? p : r);
		co_await fg_Suspend();
		co_return x; // C (reported by f9e5b751093e): a reference to what a conditional over two locals points to
	}
	TCFuture<int> f_LocalReference()
	{
		int const *p = &mp_FV[0];
		int const *&rp = p;
		int const *q = rp;
		co_await fg_Suspend();
		co_return *q; // W (decided round 359): `int const *&rp = p` is a reference that isn't const to the pointer local, which makes the shared routine stop tracking p; that fails closed, the routine's rule, and the credit follows it
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'q' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_ConstLocalReference()
	{
		int const *p = &mp_FV[0];
		int const *const &rp = p;
		int const *q = rp;
		co_await fg_Suspend();
		co_return *q; // C (reported by f9e5b751093e): through a local reference to const to a pointer local
	}
	TCFuture<int> f_Changing()
	{
		int const *p = &mp_FV[0];
		int const *r = &mp_Changing[0];
		int const *q = fg_Cond() ? r : p;
		co_await fg_Suspend();
		co_return *q; // W: control: one arm into what changes
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'q' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	DMibSetInConstructor NR358L::TCVector<int> mp_FV;
	NR358L::TCVector<int> mp_Changing;
};
