// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 349, keeps-function finding 1: a keeper constructed from a keeper is
// a copy of a keeper whatever the exact types: the argument's own class is
// declared DMibKeepsGivenFunction or derives from such a class (a derived
// keeper, another specialization of the keeper template), so a kept
// parameter copied that way into a local is reported (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-concurrency.h"
using NMib::fg_Move;
struct DMibKeepsGivenFunction CKeeper
{
	CKeeper();
	template <class F> CKeeper(F &&_f) {}
	TCFuture<int> operator () () const;
};
struct CDerivedKeeper : CKeeper { using CKeeper::CKeeper; };
template <class T> struct DMibKeepsGivenFunction TCKeeper
{
	TCKeeper();
	TCKeeper(TCKeeper const &);
	template <class U> TCKeeper(TCKeeper<U> const &_Other) {}
	TCFuture<int> operator () () const;
};
DMibKeepsGivenFunction void fg_A(CKeeper _f) { CKeeper Local(_f); } // W a copy into a local
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'fg_A' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here whil{{.*}}
DMibKeepsGivenFunction void fg_B(CDerivedKeeper _f) { CKeeper Local(_f); } // W (not reported by 7a287ed2a9e1): from a derived keeper
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'fg_B' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here whil{{.*}}
DMibKeepsGivenFunction void fg_C(TCKeeper<int> _f) { TCKeeper<int> Local(_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'fg_C' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here whil{{.*}}
DMibKeepsGivenFunction void fg_D(TCKeeper<int> _f) { TCKeeper<long> Local(_f); } // W (not reported by 7a287ed2a9e1): from another specialization
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'fg_D' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here whil{{.*}}
