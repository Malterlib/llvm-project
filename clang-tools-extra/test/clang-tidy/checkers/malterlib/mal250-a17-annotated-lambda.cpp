// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Decided after Assignment 17b: a lambda whose call operator, result or a
// parameter carries an annotation is a root of its own, not spliced; its
// return is checked (in place too), and its slot views are judged in it.
#include "malterlib-actor-phase.h"
struct CD { int m_X = 0; };
inline CD g_D;
CD const *fg_Plain();
void fg_Slot(DMibStaticStorage CD const *&_rp);
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_rp' is declared to point to what has static storage duration (DMibStaticStorage), but the annotation is only for {{.*}}
struct CMetaActor : CActor { TCFuture<int> f_Take(DMibStaticStorage CD const *&_rp); };
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_rp' is declared to point to what has static storage duration (DMibStaticStorage), but it is a reference parameter{{.*}}
struct COp { DMibStaticStorage CD const *m_pDescription = nullptr; };
void f1() { CD Local; (void)[&] [[clang::annotate("malterlib-static-storage")]] () -> CD const * { return &Local; }(); }
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'operator()' is declared to give what has static storage duration (DMibStaticStorage), but what it returns here may{{.*}}
auto f2() { CD Local; auto L = [&] [[clang::annotate("malterlib-static-storage")]] () -> CD const * { return &Local; }; return L; }
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'operator()' is declared to give what has static storage duration (DMibStaticStorage), but what it returns here may{{.*}}
void f3(COp &_Op, TCActor<CMetaActor> A) { (void)A(&CMetaActor::f_Take, _Op.m_pDescription); }
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or gi{{.*}}
void f4(COp &_Op) { fg_Slot(_Op.m_pDescription); }
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or gi{{.*}}
struct CValueActor : CActor { TCFuture<int> f_Take(DMibStaticStorage CD const *_p); TCFuture<int> f_Ref(CD const *const &_rp); };
void f5(COp &_Op, TCActor<CValueActor> A) { (void)A(&CValueActor::f_Take, _Op.m_pDescription); (void)A(&CValueActor::f_Ref, _Op.m_pDescription); }
