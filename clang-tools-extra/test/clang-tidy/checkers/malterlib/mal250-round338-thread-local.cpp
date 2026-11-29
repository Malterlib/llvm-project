// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 338, thread-local findings 1 and 2: list D uses the lists' one
// definition of null (a null pointer constant or a value-initialized
// pointer); a structured binding of a thread_local decomposition names a
// part by containment of that variable (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; CPlain *m_pNext; };
using P = CPlain *;
CPlain g_Shared;
DMibReturnsThreadLocal CPlain *fg_Braces() { return {}; } // C (reported by 4ee9b306f758)
DMibReturnsThreadLocal CPlain *fg_ValueInit() { return P(); } // C (reported by 4ee9b306f758)
DMibReturnsThreadLocal CPlain *fg_Local() { CPlain *p{}; return p; } // C (reported by 4ee9b306f758)
template <class T> DMibReturnsThreadLocal T fg_Template() { return T(); } // C (reported by 4ee9b306f758)
template CPlain *fg_Template<CPlain *>();
DMibReturnsThreadLocal CPlain *fg_Null() { return nullptr; } // C
DMibReturnsThreadLocal CPlain *fg_Shared() { return &g_Shared; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'fg_Shared' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
struct CPair { CPlain m_A; CPlain m_B; };
struct CRefs { CPlain &m_A; };
DMibReturnsThreadLocal CPlain *fg_Binding() { thread_local auto [t_A, t_B] = CPair{}; return &t_A; } // C (reported by 4ee9b306f758)
DMibReturnsThreadLocal CPlain *fg_BindingArray() { thread_local CPlain t_Array[2]; auto &[a, b] = t_Array; return &a; } // W a binding of a local reference, not of the thread_local
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'fg_BindingArray' is declared to return thread-local data of the thread that calls it (DMi{{.*}}
DMibReturnsThreadLocal CPlain *fg_PlainBinding() { auto [a, b] = CPair{}; return &a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'fg_PlainBinding' is declared to return thread-local data of the thread that calls it (DMi{{.*}}
DMibReturnsThreadLocal CPlain *fg_ReferenceMember() { thread_local auto [t_A] = CRefs{g_Shared}; return &t_A; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'fg_ReferenceMember' is declared to return thread-local data of the thread that calls it ({{.*}}
