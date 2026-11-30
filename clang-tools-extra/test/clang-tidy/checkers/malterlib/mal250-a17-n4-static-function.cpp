// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0, after the second audit (N4): a function's address
// becomes a value in one function of the lowering, which forms it; the
// constant initialization of a static or thread-local local is one way.
#include "malterlib-actor-phase.h"
// Mechanism 6, part b: a pointer to a function with an annotated parameter, held in static storage.
void fg_Need(DMibStaticStorage int const *_p);
using FNeed = void (*)(int const *);
FNeed g_f = fg_Need; // B namespace-scope variable
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
inline FNeed g_fi = fg_Need; // B inline variable
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
static FNeed gs_f = &fg_Need; // B internal linkage
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
struct CS { static inline FNeed ms_f = fg_Need; }; // B static member
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void q1() { int Local = 0; static FNeed s_f = fg_Need; s_f(&Local); } // B static local initializer
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void q2() { int Local = 0; static FNeed s_f; s_f = fg_Need; s_f(&Local); } // B static local assigned
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void q3() { int Local = 0; thread_local FNeed t_f = fg_Need; t_f(&Local); } // B thread_local
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void q4() { int Local = 0; static FNeed const s_f = fg_Need; s_f(&Local); } // B static const local
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void q5() { int Local = 0; static constexpr FNeed s_f = fg_Need; s_f(&Local); } // B static constexpr local
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void q6() { int Local = 0; constexpr FNeed c_f = fg_Need; c_f(&Local); } // B constexpr local
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void q7() { int Local = 0; FNeed const c_f = fg_Need; c_f(&Local); } // B const local
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
template <class T> FNeed g_vt = fg_Need; // B variable template
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void q8() { int Local = 0; g_vt<int>(&Local); }
void q9() { int Local = 0; static FNeed s_f = fg_Need; (void)Local; } // B? static local holding it, unused (stays in static storage)
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void q10() { int Local = 0; static auto s_l = [](int const *_p) { fg_Need(_p); }; s_l(&Local); } // ok: the lambda's call verifies (B in its body)
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
