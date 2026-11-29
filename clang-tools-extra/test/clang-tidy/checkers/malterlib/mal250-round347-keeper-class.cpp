// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 347, keeps-function findings 1 and 2: the class form of
// DMibKeepsGivenFunction goes by the class whose code runs: an operator
// inherited from a base is the base's, covered only when the base is
// declared so; a constructor reached through `using Base::Base` is the
// base's constructor, covered when the base is declared so, not by the
// deriving class (lines marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
using NMib::fg_Move;
struct CRun { TCFuture<int> operator () () const; };
// Constructors.
struct DMibKeepsGivenFunction CKeeperBase { template <typename F> CKeeperBase(F _f) {} };
struct CInheritsKeeper : CKeeperBase { using CKeeperBase::CKeeperBase; };
struct CPlainBase { template <typename F> CPlainBase(F _f) {} };
struct DMibKeepsGivenFunction CDeclaredInherits : CPlainBase { using CPlainBase::CPlainBase; };
DMibKeepsGivenFunction void fg_InheritsKeeper(CRun _f) { CInheritsKeeper Keep(fg_Move(_f)); } // C (reported by e94503ca1f65): the base's constructor runs, of a class declared so
DMibKeepsGivenFunction void fg_DeclaredInherits(CRun _f) { CDeclaredInherits Keep(fg_Move(_f)); } // W (not reported by e94503ca1f65): the base's constructor runs, of a class not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'fg_DeclaredInherits' is declared to keep the callable it is given (DMibKeepsGivenFunction{{.*}}
// Operators.
struct COperatorBase { template <typename F> int operator << (F _f); };
struct DMibKeepsGivenFunction CKeeperDerived : COperatorBase {};
struct DMibKeepsGivenFunction CKeeperOperatorBase { template <typename F> int operator << (F _f); };
struct CPlainDerived : CKeeperOperatorBase {};
DMibKeepsGivenFunction void fg_DerivedOperator(CRun _f) { CKeeperDerived Keep; Keep << fg_Move(_f); } // W the operator of a base not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'fg_DerivedOperator' is declared to keep the callable it is given (DMibKeepsGivenFunction){{.*}}
DMibKeepsGivenFunction void fg_BaseOperator(CRun _f) { CPlainDerived Keep; Keep << fg_Move(_f); } // C the operator of a base declared so
