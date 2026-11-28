// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-28 (lines marked // W must warn, // C must stay clean).
#include "mal250-round319-stable.h"
int &fg_Unconst(int const &_Value) { return const_cast<int &>(_Value); }
int const &fg_Same(DMibReturnsPart() int const &_Value) { return _Value; }
int const &fg_SameUndeclared(int const &_Value) { return _Value; }
struct CA : CActor
{
	// expect warn: helper removes const
	TCFuture<int> f_Helper()
	{
		auto *p = &fg_Unconst(mp_Fixed[0]);
		co_await fg_Suspend();
		co_return *p;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// expect warn: direct cast (control)
	TCFuture<int> f_Direct()
	{
		auto *p = &const_cast<int &>(mp_Fixed[0]);
		co_await fg_Suspend();
		co_return *p;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// expect clean: helper keeps const, declared to give a part of what it
	// is given (DMibReturnsPart)
	TCFuture<int> f_Keep()
	{
		auto *p = &fg_Same(mp_Fixed[0]);
		co_await fg_Suspend();
		co_return *p;
	}
	// expect warn: the same helper not declared so, whatever its body
	TCFuture<int> f_KeepUndeclared()
	{
		auto *p = &fg_SameUndeclared(mp_Fixed[0]);
		co_await fg_Suspend();
		co_return *p;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	// expect warn: unconst of vector
	TCFuture<int> f_Vector()
	{
		auto *p = &fg_UnconstV(mp_Fixed)[0];
		co_await fg_Suspend();
		co_return *p;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	static TCVector<int> &fg_UnconstV(TCVector<int> const &_V) { return const_cast<TCVector<int> &>(_V); }
	TCVector<int> const mp_Fixed;
};
