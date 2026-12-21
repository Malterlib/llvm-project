// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalFunctions: 'fg_Listed;fg_ListedGiven;fg_ListedShared'}}" -- -I %S/Inputs

// A function that ThreadLocalFunctions names is judged by the list alone: its own annotations aren't read, neither verified in
// its body nor taken for what the list doesn't say.
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value = 0; };
inline CPlain g_Shared;
CPlain &fg_Listed();
DMibReturnsGivenThreadLocal CPlain &fg_ListedGiven();
DMibReturnsGivenThreadLocal CPlain &fg_Given(int _ThreadID);
DMibReturnsThreadLocal CPlain &fg_ListedShared() { return g_Shared; } // C [6.7.3] listed: its annotation isn't read, so its body isn't verified by it
DMibReturnsThreadLocal CPlain &fg_Shared() { return g_Shared; } // W [6.7.1] the same, not listed
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'fg_Shared' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), but what it returns here may not b{{.*}}
DMibReturnsThreadLocal CPlain &fg_ByList() { return fg_Listed(); } // C [6.7.1]
DMibReturnsThreadLocal CPlain &fg_ByListGiven() { return fg_ListedGiven(); } // C [6.7.3] the calling thread's by the list, whatever its annotation says
DMibReturnsThreadLocal CPlain &fg_ByGiven() { return fg_Given(1); } // W [6.7.1] not listed: another thread's
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'fg_ByGiven' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), but what it returns here may not {{.*}}
struct CHolder { CPlain *m_p = nullptr; };
void fg_StoreListed(CHolder &_Holder) { _Holder.m_p = &fg_ListedGiven(); } // W [6.7.3] thread-local data by the list, stored
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to threa{{.*}}
void fg_StoreGiven(CHolder &_Holder) { _Holder.m_p = &fg_Given(1); } // C [6.7.1] a given thread's
DMibReturnsThreadLocal DMibReturnsGivenThreadLocal CPlain &fg_Both(int _ThreadID); // W [1.5.2] both thread-local results
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'fg_Both' is declared both DMibReturnsThreadLocal and DMibReturnsGivenThreadLocal, which is a misuse: its result is the data of one thread, {{.*}}
