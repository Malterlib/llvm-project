// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: old}}" -- -I %S/Inputs


// Fix list 1 of Assignment 34, item 3 (CONTRACTS.md §2.8, after the first audit of this rule): the given form is
// stricter than the old engine: a call of the thread named (a function declared DMibReturnsGivenThreadLocal, a listed
// function in its explicit-thread form) proves it only when at least one of its arguments is one of the annotated
// function's own parameters passed on (as it is, or through a conditional's arms, a conversion, a recognised move, a
// local whose every store is one); constants, a calling-thread call, members only, or the parameter changed: reported.
// The audit's min/given.cpp (fg_Wrong*, fg_Right*: the old engine reports both of each spelled pair through the
// statement expression, the throw arm and __builtin_addressof, and neither plain one), and the real shape: a member
// storage index beside the thread (f_Member). Both engines pinned; the old engine is silent on every wrong form here
// but those three spellings.
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
int fg_CurrentThread();
bool fg_B();
DMibReturnsGivenThreadLocal CPlain &fg_GivenRef(int _Thread);
DMibReturnsGivenThreadLocal CPlain *fg_Wrong1(int _Thread) { return ({ &fg_GivenRef(fg_CurrentThread()); }); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:69: warning: 'fg_Wrong1' is declared to return thread-local data of the thread its arguments name (DMibReturnsGiv{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:69: warning: 'fg_Wrong1' is declared to return thread-local data of the thread its arguments name (DMibReturnsGiv{{.*}}
DMibReturnsGivenThreadLocal CPlain *fg_Right1(int _Thread) { return ({ &fg_GivenRef(_Thread); }); }
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:69: warning: 'fg_Right1' is declared to return thread-local data of the thread its arguments name (DMibReturnsGiv{{.*}}
DMibReturnsGivenThreadLocal CPlain *fg_Wrong2(int _Thread) { return fg_B() ? &fg_GivenRef(fg_CurrentThread()) : throw 1; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:69: warning: 'fg_Wrong2' is declared to return thread-local data of the thread its arguments name (DMibReturnsGiv{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:69: warning: 'fg_Wrong2' is declared to return thread-local data of the thread its arguments name (DMibReturnsGiv{{.*}}
DMibReturnsGivenThreadLocal CPlain *fg_Right2(int _Thread) { return fg_B() ? &fg_GivenRef(_Thread) : throw 1; }
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:69: warning: 'fg_Right2' is declared to return thread-local data of the thread its arguments name (DMibReturnsGiv{{.*}}
DMibReturnsGivenThreadLocal CPlain *fg_Wrong3(int _Thread) { return __builtin_addressof(*&fg_GivenRef(fg_CurrentThread())); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:69: warning: 'fg_Wrong3' is declared to return thread-local data of the thread its arguments name (DMibReturnsGiv{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:69: warning: 'fg_Wrong3' is declared to return thread-local data of the thread its arguments name (DMibReturnsGiv{{.*}}
DMibReturnsGivenThreadLocal CPlain *fg_Right3(int _Thread) { return __builtin_addressof(*&fg_GivenRef(_Thread)); }
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:69: warning: 'fg_Right3' is declared to return thread-local data of the thread its arguments name (DMibReturnsGiv{{.*}}
DMibReturnsGivenThreadLocal CPlain *fg_WrongDirect(int _Thread) { return &fg_GivenRef(fg_CurrentThread()); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:74: warning: 'fg_WrongDirect' is declared to return thread-local data of the thread its arguments name (DMibRetur{{.*}}
DMibReturnsGivenThreadLocal CPlain *fg_WrongConstant(int _Thread) { return &fg_GivenRef(0); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:76: warning: 'fg_WrongConstant' is declared to return thread-local data of the thread its arguments name (DMibRet{{.*}}
DMibReturnsGivenThreadLocal void *fg_Get(int _Thread, int _iStorage);
struct CStorage
{
	int m_i = 0;
	int m_Thread = 0;
	DMibReturnsGivenThreadLocal void *f_Member(int _Thread) { return fg_Get(_Thread, m_i); } // C a member storage index beside the thread
	DMibReturnsGivenThreadLocal void *f_MemberOnly(int _Thread) { return fg_Get(m_Thread, m_i); } // W members only
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:71: warning: 'f_MemberOnly' is declared to return thread-local data of the thread its arguments name (DMibReturns{{.*}}
	DMibReturnsGivenThreadLocal void *f_Local(int _Thread) { int Thread = _Thread; return fg_Get(Thread, m_i); } // C a local made from the parameter
	DMibReturnsGivenThreadLocal void *f_Converted(long _Thread) { return fg_Get(int(_Thread), m_i); } // C converted
	DMibReturnsGivenThreadLocal void *f_Reassigned(int _Thread) { _Thread = fg_CurrentThread(); return fg_Get(_Thread, m_i); } // W the parameter changed
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:101: warning: 'f_Reassigned' is declared to return thread-local data of the thread its arguments name (DMibReturns{{.*}}
	DMibReturnsGivenThreadLocal void *f_Conditional(int _Thread) { return fg_Get(fg_B() ? _Thread : 0, m_i); } // W one arm a constant
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:72: warning: 'f_Conditional' is declared to return thread-local data of the thread its arguments name (DMibReturn{{.*}}
	DMibReturnsGivenThreadLocal void *f_Constants(int _Thread) { return fg_Get(0, 1); } // W constants
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:70: warning: 'f_Constants' is declared to return thread-local data of the thread its arguments name (DMibReturnsG{{.*}}
	DMibReturnsGivenThreadLocal void *f_Reference(int const &_Thread) { return fg_Get(_Thread, m_i); } // W a reference parameter: what it refers to isn't a local the body tracks (fix list 3 of Assignment 35, G1)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:77: warning: 'f_Reference' is declared to return thread-local data of the thread its arguments name (DMibReturn{{.*}}
	DMibReturnsGivenThreadLocal void *f_Chain(int _Thread) { return fg_Get(_Thread, m_i); } // C
	DMibReturnsGivenThreadLocal CPlain *f_Through(int _Thread) { return fg_Right1(_Thread); } // C another given function given the parameter
	DMibReturnsGivenThreadLocal CPlain *f_ThroughWrong(int _Thread) { return fg_Right1(fg_CurrentThread()); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:75: warning: 'f_ThroughWrong' is declared to return thread-local data of the thread its arguments name (DMibRetur{{.*}}
};
