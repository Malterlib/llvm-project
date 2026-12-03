// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: old}}" -- -I %S/Inputs

// Fix list 3 of Assignment 35, G1 and G2 (reviews/audit-part-1; CONTRACTS.md §2.9's following block, "The given form,
// made exact"): a given-thread call proves DMibReturnsGivenThreadLocal only with the function's own parameter passed on
// by the closed list (itself; a conditional both of whose arms are passed on; an integral conversion between integer
// types, not to bool; a recognised move; a local made only from it), the parameter never changed or untracked anywhere in
// the body (the test of a local: its address taken, a non-const reference, a capture). The old engine proves any explicit
// thread argument (OLD: nothing reported).
#include "malterlib-actor-phase.h"
namespace NG
{
	DMibReturnsGivenThreadLocal void *fg_Get(int _Thread, int _iStorage);
	DMibReturnsGivenThreadLocal void *fg_GetL(long _Thread, int _iStorage);
	void fg_SetInt(int *_p);
	void fg_SetIntRef(int &_r);
	void fg_UseConst(int const &_r);

	DMibReturnsGivenThreadLocal void *fg_W1(int _Thread) { fg_SetInt(&_Thread); return fg_Get(_Thread, 0); } // T:W its address given to a callee
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:85: warning: 'fg_W1' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenTh{{.*}}
	DMibReturnsGivenThreadLocal void *fg_W2(int _Thread) { fg_SetIntRef(_Thread); return fg_Get(_Thread, 0); } // T:W given by non-const reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:87: warning: 'fg_W2' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenTh{{.*}}
	DMibReturnsGivenThreadLocal void *fg_W3(int _Thread) { int *p = &_Thread; *p = 0; return fg_Get(_Thread, 0); } // T:W written through its address
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:91: warning: 'fg_W3' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenTh{{.*}}
	DMibReturnsGivenThreadLocal void *fg_W4(int _Thread) { __builtin_memset(&_Thread, 0, sizeof _Thread); return fg_Get(_Thread, 0); } // T:W memset
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:111: warning: 'fg_W4' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenTh{{.*}}
	DMibReturnsGivenThreadLocal void *fg_W5(int _Thread) { [&] { _Thread = 1; }(); return fg_Get(_Thread, 0); } // T:W a lambda in place
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:88: warning: 'fg_W5' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenTh{{.*}}
	DMibReturnsGivenThreadLocal void *fg_W6(int _Thread) { return fg_Get(-_Thread, 0); } // T:W negated
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_W6' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenTh{{.*}}
	DMibReturnsGivenThreadLocal void *fg_W7(int _Thread) { return fg_Get(~_Thread, 0); } // T:W complemented
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_W7' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenTh{{.*}}
	DMibReturnsGivenThreadLocal void *fg_W8(int _Thread) { return fg_Get(!_Thread, 0); } // T:W not
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_W8' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenTh{{.*}}
	DMibReturnsGivenThreadLocal void *fg_W9(int _Thread) { return fg_Get((bool)_Thread, 0); } // T:W to bool
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_W9' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenTh{{.*}}
	DMibReturnsGivenThreadLocal void *fg_W10(int _Thread) { int t = -_Thread; return fg_Get(t, 0); } // T:W a local made from it negated
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:83: warning: 'fg_W10' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenT{{.*}}
	DMibReturnsGivenThreadLocal void *fg_W11(int _Thread) { return fg_GetL(-(long)_Thread, 0); } // T:W converted then negated
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:65: warning: 'fg_W11' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenT{{.*}}
	DMibReturnsGivenThreadLocal void *fg_W12(int _Thread) { return fg_Get(+_Thread, 0); } // T:W unary plus
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:65: warning: 'fg_W12' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenT{{.*}}

	DMibReturnsGivenThreadLocal void *fg_C1(int _Thread) { return fg_Get(_Thread, 0); } // T:C itself
	DMibReturnsGivenThreadLocal void *fg_C2(int _Thread) { return fg_GetL((long)_Thread, 0); } // T:C an integral conversion
	DMibReturnsGivenThreadLocal void *fg_C3(short _Thread) { return fg_Get(_Thread, 0); } // T:C an implicit integral conversion
	DMibReturnsGivenThreadLocal void *fg_C4(int _Thread, bool _b) { return fg_Get(_b ? _Thread : (int)(long)_Thread, 0); } // T:C a conditional of two passed-on forms
	DMibReturnsGivenThreadLocal void *fg_C5(int _Thread) { int t = _Thread; return fg_Get(t, 0); } // T:C a local made only from it
	DMibReturnsGivenThreadLocal void *fg_C6(int _Thread) { fg_UseConst(_Thread); return fg_Get(_Thread, 0); } // T:W new only: bound to a reference to const, which the taking pass counts (the known kind of a local given to a reference-to-const parameter)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:86: warning: 'fg_C6' is declared to return thread-local data of the thread its arguments name (DMibReturnsGivenTh{{.*}}
}
