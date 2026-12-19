// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 360, keeps-function findings 1 and 2, list C: a bound actor call is a
// TEMPORARY of its full expression only awaited, with a member function or
// conversion of its own called on it, or as a discarded expression
// statement (not the value of a statement expression, which is handed on).
// Given as an argument it is kept when the object it is given to holds it,
// the left side of an assignment first (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-concurrency.h"
struct CCallable { TCFuture<int> operator () () const; };
struct CRunner : CActor
{
	TCFuture<int> f_Kept(DMibKeepsGivenFunction CCallable _f);
};
using CBound = NMib::NConcurrency::TCBoundActorCall<int, false>;
template <typename T> struct TCOptional { TCOptional &operator = (T &&_Value); T &operator * (); alignas(T) unsigned char m_Storage[sizeof(T)]; };
struct CHolder { CBound m_Bound; TCOptional<CBound> m_Pending; };
inline CBound g_Bound;
void fg_TakeBound(CBound &&_Bound);
void fg_ToMember(CHolder &_Holder, TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { _Holder.m_Bound = _Actor(&CRunner::f_Kept, fg_Move(_f)); } // W (not reported by c394e821a4bb): assigned to a member
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: 'fg_ToMember' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '{{.*}}
void fg_ToOptional(CHolder &_Holder, TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { _Holder.m_Pending = _Actor(&CRunner::f_Kept, fg_Move(_f)); } // W (not reported by c394e821a4bb): assigned to an optional-like member
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: 'fg_ToOptional' is declared to keep the callable it is given (DMibKeepsGivenFunction), but{{.*}}
void fg_ToGlobal(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { g_Bound = _Actor(&CRunner::f_Kept, fg_Move(_f)); } // W (not reported by c394e821a4bb): assigned to a global
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'fg_ToGlobal' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '{{.*}}
auto fg_Reassigned(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { auto B = _Actor(&CRunner::f_Kept, CCallable()); B = _Actor(&CRunner::f_Kept, fg_Move(_f)); return B; } // W (not reported by c394e821a4bb): assigned to a local returned
// CHECK-MESSAGES: :[[@LINE-1]]:161: warning: 'fg_Reassigned' is declared to keep the callable it is given (DMibKeepsGivenFunction), but{{.*}}
auto fg_StatementValue(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { auto X = ({ _Actor(&CRunner::f_Kept, fg_Move(_f)); }); return X; } // W (not reported by c394e821a4bb): the value of a statement expression, kept in a local
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'fg_StatementValue' is declared to keep the callable it is given (DMibKeepsGivenFunction),{{.*}}
auto fg_StatementReturned(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return ({ _Actor(&CRunner::f_Kept, fg_Move(_f)); }); } // W (not reported by c394e821a4bb): the value of a statement expression, returned
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'fg_StatementReturned' is declared to keep the callable it is given (DMibKeepsGivenFunctio{{.*}}
auto fg_StatementLabel(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return ({ L: _Actor(&CRunner::f_Kept, fg_Move(_f)); }); } // W (not reported by c394e821a4bb): the same through a label
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'fg_StatementLabel' is declared to keep the callable it is given (DMibKeepsGivenFunction),{{.*}}
TCFuture<int> fg_Awaited(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { co_return co_await _Actor(&CRunner::f_Kept, fg_Move(_f)); } // C: awaited
TCFuture<int> fg_Called(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return _Actor(&CRunner::f_Kept, fg_Move(_f)).f_Call(); } // C: f_Call of its own
TCFuture<int> fg_Converted(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { return _Actor(&CRunner::f_Kept, fg_Move(_f)); } // C: its conversion to a future
TCFuture<int> fg_Discarded(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { _Actor(&CRunner::f_Kept, fg_Move(_f)); co_return 0; } // C: a discarded expression statement
void fg_GivenOn(TCActor<CRunner> _Actor, DMibKeepsGivenFunction CCallable _f) { fg_TakeBound(_Actor(&CRunner::f_Kept, fg_Move(_f))); } // W (Assignment 91 item 1b): given to a free function's rvalue reference parameter, which can keep it, by its declaration
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'fg_GivenOn' is declared to keep the callable it is given (D{{.*}}
// Round 360, keeps-function finding 3: round 358's refusal is for actor calls
// only; another operator of the handle's class is judged by C1(d).
TCFuture<int> fg_ActorSlash(TCActor<CActor> _Actor, DMibKeepsGivenFunction CCallable _f) { return _Actor / fg_Move(_f); } // C (reported by c394e821a4bb): TCActor's operator /, not an actor call
