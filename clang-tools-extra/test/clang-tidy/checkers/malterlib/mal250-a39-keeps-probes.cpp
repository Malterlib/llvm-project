// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: old}}" -- -I %S/Inputs

// Assignment 39 (CONTRACTS.md §2.6): shapes the engine differential on the reviewers' probes found, by both engines.
// A friend function template's specializations are verified (the body rule's definitions include them); a call operator
// with an explicit object is called in place as one with an implicit object; a copy constructor given a default
// argument of a class type is looked through; a coroutine whose promise converts what it awaits into another class
// doesn't await the call's future (not C2). Where they differ: fg_StaticOperator (a static call operator uses no
// object: only the old engine reports its call); fg_LocalReference's use through the reference (the new engine reports
// the binding and the use, the old engine the binding).
#include "malterlib-concurrency.h"
using NMib::fg_Move;
struct CRun { TCFuture<int> operator () () const; };
template <typename F> TCFuture<int> fg_Drops(F _f) { return {}; }
template <typename F> DMibKeepsGivenFunction void fg_Keep(F _f);
template <typename T> struct TCHost
{
	template <typename F> DMibKeepsGivenFunction friend void fg_FriendT(TCHost *, F _f) { fg_Drops(_f); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:97: warning: 'fg_FriendT' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:97: warning: 'fg_FriendT' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_{{.*}}
	template <typename F> DMibKeepsGivenFunction friend void fg_FriendKeep(TCHost *, F _f) { fg_Keep(_f); } // C
};
inline void fg_UseFriends() { fg_FriendT(static_cast<TCHost<int> *>(nullptr), CRun{}); fg_FriendKeep(static_cast<TCHost<int> *>(nullptr), CRun{}); }

struct CExplicit { TCFuture<int> operator () (this CExplicit const &); };
DMibKeepsGivenFunction TCFuture<int> fg_ExplicitAwaited(CExplicit _f) { co_return co_await _f(); } // C
DMibKeepsGivenFunction TCFuture<int> fg_ExplicitLater(CExplicit _f) { auto x = _f(); co_return 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:80: warning: 'fg_ExplicitLater' is declared to keep the callable it is given (DMibKeepsGivenFunction), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:80: warning: 'fg_ExplicitLater' is declared to keep the callable it is given (DMibKeepsGivenFunction), {{.*}}

struct CTag { CTag(); CTag(CTag const &); ~CTag(); };
struct CDefaultCopy { CDefaultCopy(); CDefaultCopy(CDefaultCopy const &, CTag = CTag()); ~CDefaultCopy(); TCFuture<int> operator () () const; };
DMibKeepsGivenFunction void fg_DefaultCopy(CDefaultCopy _f) { fg_Keep(_f); } // C
DMibKeepsGivenFunction void fg_DefaultCopyDropped(CDefaultCopy _f) { fg_Drops(_f); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:79: warning: 'fg_DefaultCopyDropped' is declared to keep the callable it is given (DMibKeepsGivenFuncti{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:79: warning: 'fg_DefaultCopyDropped' is declared to keep the callable it is given (DMibKeepsGivenFuncti{{.*}}

struct CConverted { template <class T> CConverted(T &&); bool await_ready(); void await_suspend(std::coroutine_handle<>); int await_resume(); };
struct CConvertingTask
{
	struct promise_type
	{
		CConvertingTask get_return_object();
		std::suspend_never initial_suspend();
		std::suspend_never final_suspend() noexcept;
		void return_value(int);
		void unhandled_exception();
		CConverted await_transform(CConverted);
	};
};
DMibKeepsGivenFunction CConvertingTask fg_Converting(CRun _f) { co_await _f(); co_return 0; } // W what is awaited is converted
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:74: warning: 'fg_Converting' is declared to keep the callable it is given (DMibKeepsGivenFunction), but{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:74: warning: 'fg_Converting' is declared to keep the callable it is given (DMibKeepsGivenFunction), but{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_NotConverting(CRun _f) { co_await _f(); co_return 0; } // C

struct CStatic { static TCFuture<int> operator () (); };
DMibKeepsGivenFunction void fg_StaticOperator(CStatic _f) { (void)_f(); } // C (the old engine reports: a static call operator uses no object)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:67: warning: 'fg_StaticOperator' is declared to keep the callable it is given (DMibKeepsGivenFunction),{{.*}}

void fg_Escape(CRun _f);
DMibKeepsGivenFunction void fg_LocalReference(CRun _f)
{
	auto &r = _f; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:12: warning: 'fg_LocalReference' is declared to keep the callable it is given (DMibKeepsGivenFunction),{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:12: warning: 'fg_LocalReference' is declared to keep the callable it is given (DMibKeepsGivenFunction),{{.*}}
	fg_Escape(r); // W (the new engine; the old engine reports the binding)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:12: warning: 'fg_LocalReference' is declared to keep the callable it is given (DMibKeepsGivenFunction),{{.*}}
}
