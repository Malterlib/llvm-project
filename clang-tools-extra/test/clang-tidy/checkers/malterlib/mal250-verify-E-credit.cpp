// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// VERIFY-GRAMMAR E, crediting by declarations only: what a call gives is
// stable only by its callee's declaration (accepted, marked C); anything else
// a call gives is credited as nothing (reported, marked W), whatever the
// callee's body.
#include "malterlib-actor-phase.h"

TCFuture<int> fg_Suspend();
namespace NE
{
	template <typename t_CValue>
	struct TCVector
	{
		t_CValue &operator [] (int _Index);
		t_CValue const &operator [] (int _Index) const;
		void f_Clear();
	};
}
template <typename t_CValue> using TCVec = NE::TCVector<t_CValue>;

int const *fg_Part(DMibReturnsPart TCVec<int> const &_Values, TCVec<int> const &_Other) { return &_Values[0]; }
int const *fg_Both(DMibReturnsPart TCVec<int> const &_First, DMibReturnsPart TCVec<int> const &_Second, bool _b)
{
	return _b ? &_First[0] : &_Second[0];
}
int const *fg_Undeclared(TCVec<int> const &_Values) { return &_Values[0]; }
TCFuture<int const *> fg_FindIn(DMibReturnsPart TCVec<int> const &_Values);
TCFuture<int const *> fg_FindUndeclared(TCVec<int> const &_Values);

struct CCredit : CActor
{
	DMibActorEntriesOf(mp_Fixed) int const *fp_Entry() const;
	DMibActorEntriesOf(mp_Living) int const *fp_LivingEntry() const;
	int const *fp_Undeclared() const { return &mp_Fixed[0]; }

	TCFuture<int> f_Accessor()
	{
		int const *p = &mp_Fixed[0]; // an accessor of a declared owner, by its declared result
		co_await fg_Suspend();
		co_return *p; // C
	}
	TCFuture<int> f_Part()
	{
		int const *p = fg_Part(mp_Fixed, mp_Changing); // the other argument doesn't matter
		co_await fg_Suspend();
		co_return *p; // C
	}
	TCFuture<int> f_PartOfChanging()
	{
		int const *p = fg_Part(mp_Changing, mp_Fixed);
		co_await fg_Suspend();
		co_return *p; // W a part of what changes
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a s{{.*}}
	}
	TCFuture<int> f_Both(bool _b)
	{
		int const *p = fg_Both(mp_Fixed, mp_Changing, _b);
		co_await fg_Suspend();
		co_return *p; // W only what all the parts named have
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a s{{.*}}
	}
	TCFuture<int> f_BothStable(bool _b)
	{
		int const *p = fg_Both(mp_Fixed, mp_Fixed, _b);
		co_await fg_Suspend();
		co_return *p; // C
	}
	TCFuture<int> f_Entry()
	{
		int const *p = fp_Entry();
		co_await fg_Suspend();
		co_return *p; // C an entry of a const member, on `this`
	}
	TCFuture<int> f_Moved()
	{
		int const *p = &NMib::fg_Move(mp_Fixed)[0];
		co_await fg_Suspend();
		co_return *p; // C a recognised move gives its argument
	}
	TCFuture<int> f_Awaited()
	{
		int const *p = co_await fg_FindIn(mp_Fixed);
		co_await fg_Suspend();
		co_return *p; // C an awaited coroutine declared so
	}
	TCFuture<int> f_AwaitedUndeclared()
	{
		int const *p = co_await fg_FindUndeclared(mp_Fixed);
		co_await fg_Suspend();
		co_return *p; // C (not a lookup into the actor the checks report: an awaited free coroutine; were it one, nothing would credit it)
	}
	TCFuture<int> f_Undeclared()
	{
		int const *p = fg_Undeclared(mp_Fixed);
		int const *q = fp_Undeclared();
		co_await fg_Suspend();
		co_return *p + *q; // W whatever their bodies give
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:19: warning: 'q' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_InPlace()
	{
		int const *p = [this] { return &mp_Fixed[0]; }();
		co_await fg_Suspend();
		co_return *p; // W what a lambda called in place gives is a boundary
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a s{{.*}}
	}

	DMibActorEntries(Destroy) TCVec<int> const mp_Fixed;
	DMibActorEntries(Destroy) TCVec<int> mp_Living;
	TCVec<int> mp_Changing;
};
