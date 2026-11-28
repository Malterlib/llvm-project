// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 335, keeps-function finding 1: a parameter of the keeper's own class
// is never one of the class form's kept parameters; a copy or move
// assignment and a forwarding constructor template chosen for a keeper copy
// a keeper like the copy constructor (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-concurrency.h"
using NMib::fg_Move;
struct DMibKeepsGivenFunction CKeeper
{
	TCFuture<int> operator () () const;
};
struct DMibKeepsGivenFunction CMoveAssigned
{
	CMoveAssigned() = default;
	CMoveAssigned(CMoveAssigned const &) = default;
	CMoveAssigned &operator = (CMoveAssigned &&_Other);
	TCFuture<int> operator () () const;
};
struct DMibKeepsGivenFunction CForwarding
{
	CForwarding() = default;
	template <typename F> CForwarding(F &&_f);
	TCFuture<int> operator () () const;
};
void fg_Escape(CKeeper _f);
void fg_EscapeMoved(CMoveAssigned _f);
void fg_EscapeForwarded(CForwarding _f);
DMibKeepsGivenFunction void fg_V1(CKeeper _f)
{
	CKeeper Local;
	Local = _f; // W (not reported by 023bd083b264) the implicit copy assignment copies a keeper
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'fg_V1' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
	fg_Escape(fg_Move(Local));
}
DMibKeepsGivenFunction void fg_V2(CKeeper _f)
{
	CKeeper Local(_f); // W the implicit copy constructor
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'fg_V2' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' ca{{.*}}
	fg_Escape(fg_Move(Local));
}
DMibKeepsGivenFunction void fg_Moved(CMoveAssigned _f)
{
	CMoveAssigned Local;
	Local = fg_Move(_f); // W (not reported by 023bd083b264) the declared move assignment
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'fg_Moved' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f'{{.*}}
	fg_EscapeMoved(fg_Move(Local));
}
DMibKeepsGivenFunction void fg_Forwarded(CForwarding _f)
{
	CForwarding Local(_f); // W (not reported by 023bd083b264) the forwarding constructor template
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'fg_Forwarded' is declared to keep the callable it is given (DMibKeepsGivenFunction), but {{.*}}
	fg_EscapeForwarded(fg_Move(Local));
}
