// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 354, keeps-function finding 1: "does this callee vouch for this
// origin" is ONE test for every C1 path (vouchesForOrigin): the callee's own
// declaration first, then the class form, never for a keeper origin; an
// actor call (C1(e)) only by a target parameter itself declared kept (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
void detach(TCFuture<int>);
struct CCallableBase { TCFuture<int> operator () () const; };
struct DMibKeepsGivenFunction CKeeperB : CCallableBase { };
struct DMibKeepsGivenFunction CKeeperActor : CActor { TCFuture<int> operator % (CCallableBase _f); };
struct CPlainActor : CActor { TCFuture<int> operator % (CCallableBase _f); };
struct CKeptActor : CActor { TCFuture<int> f_Run(DMibKeepsGivenFunction CCallableBase _f); };
struct CPlainCallable : CCallableBase { };
void fg_ActorVal(DMibKeepsGivenFunction CKeeperB _f, TCActor<CKeeperActor> _A) { detach(_A(&CKeeperActor::operator %, _f)); } // W (not reported by 26f5f16ff3ef): a keeper origin, the class form of a keeper actor
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'fg_ActorVal' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go he{{.*}}
void fg_DirectVal(DMibKeepsGivenFunction CKeeperB _f, CKeeperActor &_A) { detach(_A % _f); } // W: the same operator called directly
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'fg_DirectVal' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go h{{.*}}
void fg_ActorPlain(DMibKeepsGivenFunction CKeeperB _f, TCActor<CPlainActor> _A) { detach(_A(&CPlainActor::operator %, _f)); } // W: an actor whose operator isn't covered
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'fg_ActorPlain' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go {{.*}}
void fg_ActorPlainOrigin(DMibKeepsGivenFunction CPlainCallable _f, TCActor<CKeeperActor> _A) { detach(_A(&CKeeperActor::operator %, _f)); } // W (not reported by 26f5f16ff3ef): not a keeper, but C1(e) takes no class form
// CHECK-MESSAGES: :[[@LINE-1]]:133: warning: 'fg_ActorPlainOrigin' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be l{{.*}}
void fg_ActorKept(DMibKeepsGivenFunction CKeeperB _f, TCActor<CKeptActor> _A) { detach(_A(&CKeptActor::f_Run, _f)); } // C: a target parameter itself declared kept, a keeper origin
void fg_ActorKeptPlain(DMibKeepsGivenFunction CPlainCallable _f, TCActor<CKeptActor> _A) { detach(_A(&CKeptActor::f_Run, _f)); } // C: a target parameter itself declared kept
