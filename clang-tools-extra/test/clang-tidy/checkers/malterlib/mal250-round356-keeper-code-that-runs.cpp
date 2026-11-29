// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 356, keeps-function findings 1 and 3: the keeper-copy look-through
// asks whether the class form covers THE CODE THAT RUNS
// (keepsGivenFunctionByClass of the constructor: an inherited constructor is
// its base's, an explicit specialization has only its own annotation).
// Order without exception, a copy or move constructor included: the
// callee's own declaration first, then the class form by the code that
// runs, then nothing vouches (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-concurrency.h"
struct CCallableBase { TCFuture<int> operator () () const; };
struct DMibKeepsGivenFunction CKeeperK : CCallableBase { };
struct CPlainCallable : CCallableBase { };
struct CBaseN { CBaseN(CCallableBase const &_f); TCFuture<int> operator () () const; };
struct DMibKeepsGivenFunction CDerivedK : CBaseN { using CBaseN::CBaseN; };
template <typename T> struct DMibKeepsGivenFunction TCKeeper { TCKeeper(CCallableBase const &_f); TCFuture<int> operator () () const; };
template <> TCKeeper<int>::TCKeeper(CCallableBase const &_f);
struct CHolder
{
	DMibKeepsGivenFunction CHolder(CHolder const &_Other);
	TCFuture<int> operator () () const;
};
DMibKeepsGivenFunction void fg_KeepD(CDerivedK _d);
DMibKeepsGivenFunction void fg_Keeper(CKeeperK _f) { fg_KeepD(_f); } // W (not reported by 7621b778fe18): a keeper given to the inherited constructor of a base that isn't a keeper
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'fg_Keeper' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here{{.*}}
DMibKeepsGivenFunction void fg_Plain(CPlainCallable _f) { fg_KeepD(_f); } // W: the same, a plain callable
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'fg_Plain' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here {{.*}}
DMibKeepsGivenFunction void fg_KeeperLocal(CKeeperK _f) { CDerivedK Local(_f); } // W: a keeper, a local made by the inherited constructor
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'fg_KeeperLocal' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go{{.*}}
DMibKeepsGivenFunction void fg_PlainLocal(CPlainCallable _f) { CDerivedK Local(_f); } // W: the same, a plain callable
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'fg_PlainLocal' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go {{.*}}
DMibKeepsGivenFunction void fg_KeeperSpecialized(CKeeperK _f) { TCKeeper<int> Local(_f); } // W: a keeper, an explicitly specialized constructor
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'fg_KeeperSpecialized' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be {{.*}}
DMibKeepsGivenFunction void fg_PlainSpecialized(CPlainCallable _f) { TCKeeper<int> Local(_f); } // W: the same, a plain callable
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'fg_PlainSpecialized' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be l{{.*}}
DMibKeepsGivenFunction void fg_PlainTemplate(CPlainCallable _f) { TCKeeper<long> Local(_f); } // C: a plain callable, the class form of the template
DMibKeepsGivenFunction void fg_Copy(CHolder _f) { CHolder Local(_f); } // C (reported by 7621b778fe18): a copy constructor declared kept by its own declaration vouches
