// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.0.3 (engine audit U9): a reference bound to a function
// with an annotated parameter, at namespace scope as locally, forms a pointer
// to it.
#include "malterlib-actor-phase.h"
struct CDescription { int m_Id = 0; };
void fg_Need(DMibStaticStorage CDescription const *_p);
inline void (&g_rNeed)(CDescription const *) = fg_Need;
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
inline void (*g_pNeed)(CDescription const *) = fg_Need;
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void fg_Call() { CDescription Local; g_rNeed(&Local); g_pNeed(&Local); }
void fg_LocalRef() { void (&rNeed)(CDescription const *) = fg_Need; CDescription Local; rNeed(&Local); }
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
