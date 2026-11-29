// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 356, keeps-function finding 2: the first operand of a non-member
// binary operator is the object operand whatever its type (a class, a
// function pointer, a scalar): never kept, the annotation on it a misuse
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
void detach(TCFuture<int>);
struct CRunner {};
using FFunction = TCFuture<int> (*)();
TCFuture<int> operator / (DMibKeepsGivenFunction FFunction _f, CRunner const &); // W (not reported by 7621b778fe18): a function pointer as the object operand, declared kept
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_f' is declared to be the callable 'operator/' keeps (DMibKeepsGivenFunction), but it is the object operand o{{.*}}
struct CCallable { TCFuture<int> operator () () const; };
TCFuture<int> operator % (DMibKeepsGivenFunction CCallable _f, CRunner const &); // W: a class as the object operand, declared kept
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_f' is declared to be the callable 'operator%' keeps (DMibKeepsGivenFunction), but it is the object operand o{{.*}}
DMibKeepsGivenFunction void fg_X(FFunction _f) { detach(_f / CRunner()); } // W (not reported by 7621b778fe18): given as the function-pointer object operand
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'fg_X' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here whil{{.*}}
DMibKeepsGivenFunction void fg_Y(CCallable _f) { detach(_f % CRunner()); } // W: given as the class object operand
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'fg_Y' is declared to keep the callable it is given (DMibKeepsGivenFunction), but '_f' can be let go here whil{{.*}}
