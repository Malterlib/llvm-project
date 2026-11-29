// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 339, thread-local finding 2 and the decision after round 338: a
// function still on ThreadLocalFunctions is judged by the listed rule alone
// in list D, its DMibReturnsPart parts not consulted, in both forms; a binding
// of a reference decomposition of a thread_local variable names its parts
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CData { int m_x; };
template <typename t_CData> struct TCThreadLocal
{
	DMibReturnsPart() t_CData *f_GetForThread(int _Thread);
	DMibReturnsPart() t_CData *f_Get();
};
template <typename t_CData> struct TCThreadLocalDynamic { t_CData *f_GetForThread(int _Thread); t_CData *f_Get(); };
thread_local TCThreadLocal<CData> t_TL;
thread_local TCThreadLocalDynamic<CData> t_TLD;
DMibReturnsThreadLocal CData *fg_Explicit() { return t_TL.f_GetForThread(5); } // W (not reported by 0303f031ecec)
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'fg_Explicit' is declared to return thread-local data of the thread that calls it (DMibRet{{.*}}
DMibReturnsThreadLocal CData *fg_ExplicitPlain() { return t_TLD.f_GetForThread(5); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'fg_ExplicitPlain' is declared to return thread-local data of the thread that calls it (DM{{.*}}
DMibReturnsThreadLocal CData *fg_Calling() { return t_TL.f_Get(); } // C
DMibReturnsGivenThreadLocal CData *fg_GivenCalling(int _Thread) { return t_TL.f_Get(); } // W the mirror, also at 0303f031ecec
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'fg_GivenCalling' is declared to return thread-local data of the thread its arguments name{{.*}}
DMibReturnsGivenThreadLocal CData *fg_GivenCallingPlain(int _Thread) { return t_TLD.f_Get(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'fg_GivenCallingPlain' is declared to return thread-local data of the thread its arguments{{.*}}
DMibReturnsGivenThreadLocal CData *fg_Given(int _Thread) { return t_TL.f_GetForThread(_Thread); } // C
struct CPlain { int m_Value; };
CPlain g_Shared;
DMibReturnsThreadLocal CPlain *fg_ReferenceBinding() { thread_local CPlain t_Array[2]; auto &[a, b] = t_Array; return &b; } // C (reported by 0303f031ecec)
DMibReturnsThreadLocal CPlain *fg_ReferenceBindingShared() { static CPlain s_Array[2]; auto &[a, b] = s_Array; return &b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'fg_ReferenceBindingShared' is declared to return thread-local data of the thread that cal{{.*}}
