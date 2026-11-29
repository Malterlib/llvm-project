// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 353, keeps-function findings 1 and 2: the keeper-copy rule is
// decided once, at the origin, by the class of the kept parameter itself
// (keeperOrigin), before any copy, slicing or conversion. Order of C1: a
// callee whose own parameter is declared kept vouches whatever the argument
// is, also an `operator =` so declared on a class that isn't a keeper; only
// then the class form, which never vouches for an origin that is a keeper
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
struct CCallableBase { TCFuture<int> operator () () const; };
struct DMibKeepsGivenFunction CKeeperB : CCallableBase { };
struct DMibKeepsGivenFunction CKeeperC
{
	CKeeperC();
	CKeeperC(CCallableBase const &_f);
	CKeeperC &operator = (CCallableBase const &_f);
};
struct DMibKeepsGivenFunction CKeeperV
{
	CKeeperV();
	CKeeperV(CCallableBase _f);
	CKeeperV &operator = (CCallableBase _f);
};
struct CPlainCallable : CCallableBase { };
struct CHolder
{
	template <typename F> DMibKeepsGivenFunction CHolder &operator = (F _f);
	template <typename F> DMibKeepsGivenFunction void f_Set(F _f);
	template <typename F> DMibKeepsGivenFunction CHolder(F _f);
	CHolder();
};
DMibKeepsGivenFunction void fg_Ref(CKeeperB _f) { CKeeperC Local(_f); } // W: a copy of a keeper, by reference to a base (round 351)
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'fg_Ref' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here wh{{.*}}
DMibKeepsGivenFunction void fg_RefAssign(CKeeperB _f) { CKeeperC Local; Local = _f; } // W: a copy assignment of a keeper (round 351)
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'fg_RefAssign' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go h{{.*}}
DMibKeepsGivenFunction void fg_Val(CKeeperB _f) { CKeeperV Local(_f); } // W (not reported by 3fa7def7828b): sliced into a by-value base parameter
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'fg_Val' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here wh{{.*}}
DMibKeepsGivenFunction void fg_ValAssign(CKeeperB _f) { CKeeperV Local; Local = _f; } // W (not reported by 3fa7def7828b): sliced into a by-value base parameter of operator =
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'fg_ValAssign' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go h{{.*}}
DMibKeepsGivenFunction void fg_PlainVal(CPlainCallable _f) { CKeeperV Local(_f); } // C: not a keeper, kept by the keeper's constructor
DMibKeepsGivenFunction void fg_PlainValAssign(CPlainCallable _f) { CKeeperV Local; Local = _f; } // C: not a keeper, kept by the keeper's operator =
DMibKeepsGivenFunction void fg_Set(CKeeperB _f) { CHolder H; H.f_Set(_f); } // C: C1(a), a member function declared so
DMibKeepsGivenFunction void fg_HolderAssign(CKeeperB _f) { CHolder H; H = _f; } // C (reported by 3fa7def7828b): C1(a), an operator = declared so on a class that isn't a keeper
DMibKeepsGivenFunction void fg_Construct(CKeeperB _f) { CHolder H(_f); } // C: C1(a), a constructor declared so
