// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 351, keeps-function finding 1: the keeper-copy rule asks the class of
// the argument as written, before any conversion to a base, never the class
// of the parameter: a keeper built or assigned from a keeper through a
// parameter typed as a base that isn't one is a copy, which vouches for
// nothing, in the constructor look-through and the assignment alike (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
struct CCallableBase { TCFuture<int> operator () () const; };
struct DMibKeepsGivenFunction CKeeperB : CCallableBase { };
struct DMibKeepsGivenFunction CKeeperC
{
	CKeeperC();
	CKeeperC(CCallableBase const &_f);
	template <class F> CKeeperC(F &&_f, int);
	CKeeperC &operator = (CCallableBase const &_f);
};
struct CPlainCallable : CCallableBase { };
DMibKeepsGivenFunction void fg_Base(CKeeperB _f) { CKeeperC Local(_f); } // W (not reported by 81043598c645): a copy of a keeper
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'fg_Base' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here w{{.*}}
DMibKeepsGivenFunction void fg_Assign(CKeeperB _f) { CKeeperC Local; Local = _f; } // W (not reported by 81043598c645): a copy assignment of a keeper
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'fg_Assign' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here{{.*}}
DMibKeepsGivenFunction void fg_Control(CKeeperB _f) { CKeeperC Local(_f, 0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'fg_Control' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go her{{.*}}
DMibKeepsGivenFunction void fg_Plain(CPlainCallable _f) { CKeeperC Local(_f); } // C a callable that isn't a keeper, kept by the keeper's constructor
DMibKeepsGivenFunction void fg_PlainAssign(CPlainCallable _f) { CKeeperC Local; Local = _f; } // C
