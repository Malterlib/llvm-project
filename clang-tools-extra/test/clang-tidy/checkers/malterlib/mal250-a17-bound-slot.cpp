// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.0.4: an argument of an actor call is judged as an argument
// of a direct call of the member function, the leaving row too: an annotated
// slot given where the member function's parameter can change it leaves.
#include "malterlib-actor-phase.h"
struct CD { int m_X = 0; };
inline CD g_D;
CD const *fg_Plain();
void fg_Slot(DMibStaticStorage CD const *&_rp);
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_rp' is declared to point to what has static storage duration (DMibStaticStorage), but the annotation is only for {{.*}}
struct CMetaActor : CActor { TCFuture<int> f_Take(DMibStaticStorage CD const *&_rp); };
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_rp' is declared to point to what has static storage duration (DMibStaticStorage), but it is a reference parameter{{.*}}
struct COp { DMibStaticStorage CD const *m_pDescription = nullptr; };
void f3(COp &_Op, TCActor<CMetaActor> A) { (void)A(&CMetaActor::f_Take, _Op.m_pDescription); }
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or gi{{.*}}
void f4(COp &_Op) { fg_Slot(_Op.m_pDescription); }
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or gi{{.*}}
struct CValueActor : CActor { TCFuture<int> f_Take(DMibStaticStorage CD const *_p); TCFuture<int> f_Ref(CD const *const &_rp); };
void f5(COp &_Op, TCActor<CValueActor> A) { (void)A(&CValueActor::f_Take, _Op.m_pDescription); (void)A(&CValueActor::f_Ref, _Op.m_pDescription); }
