// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Engine audit, lost line 357 p8:21: a namespace-scope reference to a
// function with an annotated parameter forms a pointer to it (CONTRACTS.md
// §2.0.3).
#include "malterlib-actor-phase.h"
struct CDescription { int m_Id = 0; };
inline CDescription g_Description;
void fg_Need(DMibStaticStorage CDescription const *_p);
template <void (*tf_Function)(CDescription const *)>
void fg_Apply(CDescription const *_p) { tf_Function(_p); }
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void fg_UseApply() { CDescription Local; fg_Apply<&fg_Need>(&Local); }
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
template <auto &tf_Function>
void fg_ApplyRef(CDescription const *_p) { tf_Function(_p); }
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void fg_UseApplyRef() { CDescription Local; fg_ApplyRef<fg_Need>(&Local); }
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
struct CNeed { void f_Need(DMibStaticStorage CDescription const *_p); };
template <void (CNeed::*tf_Function)(CDescription const *)>
void fg_ApplyMember(CNeed &_N, CDescription const *_p) { (_N.*tf_Function)(_p); }
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void fg_UseApplyMember(CNeed &_N) { CDescription Local; fg_ApplyMember<&CNeed::f_Need>(_N, &Local); }
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
// a default argument of a function pointer type
void fg_DefaultFn(void (*_pFn)(CDescription const *) = fg_Need);
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// using-declaration / alias reference
namespace NAlias { using ::fg_Need; }
void fg_ViaAlias() { CDescription Local; NAlias::fg_Need(&Local); }
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// a reference to function initialized at namespace scope
inline void (&g_rNeed)(CDescription const *) = fg_Need;
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
