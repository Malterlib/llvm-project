// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// (What only a temporary of the full expression keeps (p79): a helper made to be called holds nothing itself (an object of an
// empty class), so what its call operator is declared to keep (DMibKeepsArgument) its by-value result keeps, and that result is a
// temporary whose member function (`operator /`) gives what isn't declared to hold a view of it: nothing outlives the expression.
// The temporary kept, a result declared to hold a view of it, and an object that can hold the argument are reported.
// (W: reported, C: clean.)
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CActorHandle { CActorHandle(CActorHandle const &); int *m_p; };
struct CSubscription { CSubscription(); CSubscription(CSubscription &&); ~CSubscription(); void *m_p; };
struct CWithActor
{
	CWithActor(DMibKeepsArgument CActorHandle const &_Actor);
	template <typename tf_F> CSubscription operator / (tf_F &&_f) const { return CSubscription(); }
	template <typename tf_F> DMibUnverified DMibReturnsPart() CSubscription operator % (tf_F &&_f) const { return CSubscription(); }
	CSubscription f_Make(int _Value) const;
	CWithActor const &f_Self() const;
	CActorHandle const &mp_Actor;
};
struct CHelper { CWithActor operator () (DMibKeepsArgument CActorHandle const &_Actor) const; static CWithActor fs_With(DMibKeepsArgument CActorHandle const &_Actor); };
struct CHolder { CWithActor operator () (DMibKeepsArgument CActorHandle const &_Actor); void *m_pActor; };
extern CHelper const &g_Subscription;
extern CHolder g_Holder;
void fg_Consume(CSubscription &&_Subscription);
CSubscription fg_Returned(CActorHandle const &_Actor)
{
	return g_Subscription(_Actor) / [] {}; // C
}
CSubscription fg_Member(CActorHandle const &_Actor)
{
	return g_Subscription(_Actor).f_Make(1); // C
}
CSubscription fg_Chained(CActorHandle const &_Actor)
{
	return g_Subscription(_Actor).f_Self() / [] {}; // C: a reference to the temporary, consumed as well
}
void fg_Given(CActorHandle const &_Actor)
{
	fg_Consume(CHelper::fs_With(_Actor) / [] {}); // C: a static member function has no object
}
void fg_LocalActor()
{
	int Value = 0;
	extern CActorHandle fg_MakeActor(int *_p);
	CActorHandle Actor = fg_MakeActor(&Value);
	static CSubscription s_Subscription = g_Subscription(Actor) / [] {}; // C: the subscription isn't declared to hold a view
}
CWithActor fg_TemporaryReturned(CActorHandle const &_Actor)
{
	return g_Subscription(_Actor); // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: '_Actor' is given by reference to const, which callers trust not to be kept beyond the call, but what it desig{{.*}}
}
void fg_TemporaryKept(CActorHandle const &_Actor)
{
	static CWithActor s_With = g_Subscription(_Actor); // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_Actor' is given by reference to const, which callers trust not to be kept beyond the call, but what it desig{{.*}}
}
CSubscription fg_HoldsView(CActorHandle const &_Actor)
{
	return g_Subscription(_Actor) % [] {}; // W: declared to hold a view of its object
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it on{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:24: warning: '_Actor' is given by reference to const, which callers trust not to be kept beyond the call, but what it desig{{.*}}
}
CSubscription fg_ObjectCanKeep(CActorHandle const &_Actor)
{
	return g_Holder(_Actor) / [] {}; // W: the global object has a member to keep it in
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_Actor' is given by reference to const, which callers trust not to be kept beyond the call, but what it desig{{.*}}
}
