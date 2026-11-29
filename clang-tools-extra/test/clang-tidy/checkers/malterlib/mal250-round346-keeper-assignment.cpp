// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 346, keeps-function finding 1 (the grammar's wording corrected): a
// copy or move assignment of a keeper doesn't vouch and its result isn't
// followed; the copy it makes is reported like a copy into a local. Only the
// copy and move constructors (and the one-parameter own-class constructor of
// a keeper) are looked through (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-concurrency.h"
struct DMibKeepsGivenFunction CKeeper
{
	CKeeper();
	CKeeper(CKeeper const &);
	CKeeper &operator = (CKeeper const &);
	TCFuture<int> operator () () const;
};
DMibKeepsGivenFunction TCFuture<int> fg_Keeps(CKeeper _f);
DMibKeepsGivenFunction TCFuture<int> fg_A(CKeeper _f) { return fg_Keeps(_f); } // C the copy constructor looked through
DMibKeepsGivenFunction TCFuture<int> fg_B(CKeeper _f) { CKeeper Local; return fg_Keeps(Local = _f); } // W a copy assignment doesn't vouch, its result isn't followed
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'fg_B' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can{{.*}}
