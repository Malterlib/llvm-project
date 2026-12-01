// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.0.3: a function given as a template argument and called
// through the template parameter is a direct call, whose arguments are
// verified: no pointer formation; given on from the template parameter to a
// function, or called through a local, it is one.
#include "malterlib-actor-phase.h"
struct CDescription { int m_Id = 0; };
inline CDescription g_Description;
void fg_Need(DMibStaticStorage CDescription const *_p);
void fg_Store(void (*_pFn)(CDescription const *));
template <void (*tf_Function)(CDescription const *)>
void fg_Leak() { fg_Store(tf_Function); }
void fg_UseLeak() { fg_Leak<&fg_Need>(); }
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
template <auto &tf_Function>
void fg_LeakRef() { fg_Store(tf_Function); }
void fg_UseLeakRef() { fg_LeakRef<fg_Need>(); }
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
template <void (*tf_Function)(CDescription const *)>
void fg_CallThrough(CDescription const *_p) { auto p = tf_Function; p(_p); }
void fg_UseCallThrough() { CDescription Local; fg_CallThrough<&fg_Need>(&Local); }
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
template <void (*tf_Function)(CDescription const *)>
void fg_Apply(CDescription const *_p) { tf_Function(_p); }
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void fg_UseApply() { CDescription Local; fg_Apply<&fg_Need>(&Local); }
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
