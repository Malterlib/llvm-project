// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 337, thread-local findings 1 and 2: a static thread_local data
// member named through member access is the variable; a conditional of
// proven iterator or handle locals is judged by its arms, as the pointer form
// is (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; CPlain *m_pNext; };
struct CHolder { static thread_local CPlain ms_Plain; static CPlain ms_Shared; };
CHolder g_Holder;
DMibReturnsThreadLocal CPlain &fg_Qualified() { return CHolder::ms_Plain; } // C
DMibReturnsThreadLocal CPlain &fg_Member() { return g_Holder.ms_Plain; } // C (reported by 31f22b1feb8a)
DMibReturnsThreadLocal CPlain &fg_Arrow(CHolder *_pHolder) { return _pHolder->ms_Plain; } // C (reported by 31f22b1feb8a)
DMibReturnsThreadLocal CPlain &fg_Shared() { return g_Holder.ms_Shared; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'fg_Shared' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
struct CIter { CPlain *m_p; CPlain &operator*() const; CPlain *operator->() const; CIter &operator++(); bool operator==(CIter const &) const; };
DMibReturnsThreadLocal CIter fg_ThreadIter();
DMibReturnsThreadLocal CPlain *fg_ThreadPointer();
CIter fg_SharedIter();
DMibReturnsThreadLocal CIter fg_Conditional(bool _b) { CIter It1 = fg_ThreadIter(); CIter It2 = fg_ThreadIter(); return _b ? It1 : It2; } // C (reported by 31f22b1feb8a)
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'fg_Conditional' is declared to return thread-local data of the thread that calls it (DMibReturnsThr{{.*}}
DMibReturnsThreadLocal CIter fg_ConditionalShared(bool _b) { CIter It1 = fg_ThreadIter(); CIter It2 = fg_SharedIter(); return _b ? It1 : It2; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: 'fg_ConditionalShared' is declared to return thread-local data of the thread that calls it{{.*}}
DMibReturnsThreadLocal CIter fg_ConditionalStepped(bool _b) { CIter It1 = fg_ThreadIter(); CIter It2 = fg_ThreadIter(); ++It2; return _b ? It1 : It2; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'fg_ConditionalStepped' is declared to return thread-local data of the thread that calls i{{.*}}
DMibReturnsThreadLocal CPlain *fg_ConditionalPointer(bool _b) { CPlain *p1 = fg_ThreadPointer(); CPlain *p2 = fg_ThreadPointer(); return _b ? p1 : p2; } // C
