// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A class by value that holds a view of thread-local data is thread-local data too (6.7.2, R29); a closure in place is a part of
// the body for a function declared DMibReturnsThreadLocal (R39, R40).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value = 0; };
struct CRec { CPlain *m_p = nullptr; };
inline CPlain g_Shared;
inline CRec g_Rec;
extern thread_local CPlain t_X;
CRec fg_RecOf(DMibReturnsPart() CPlain &_Plain);
DMibReturnsThreadLocal CPlain &fg_Hidden();
DMibReturnsThreadLocal CRec f_21() { return fg_RecOf(g_Shared); } // W [6.7.2]
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'f_21' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), but what it returns here may not be; re{{.*}}
DMibReturnsThreadLocal CPlain *f_22() { auto f = [] { return &g_Shared; }; return f(); } // W [3.3.4]
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'f_22' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), but what it returns here may not be; re{{.*}}
DMibReturnsThreadLocal CPlain *f_23() { CPlain *p = &t_X; [&] { p = &g_Shared; }(); return p; } // W [2.1.5]
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'f_23' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), but what it returns here may not be; re{{.*}}
