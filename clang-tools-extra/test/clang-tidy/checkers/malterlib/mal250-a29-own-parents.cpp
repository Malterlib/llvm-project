// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// Assignment 29: the old engine's const condition is a walk up the parents a body has; code that only a type reaches
// (a local class or a block of a lambda in an alias template, whose closure type only the template's type makes: that lambda
// is not analysed) has none in the translation unit's parent map, and its own body's are taken. The object of a
// member call on the annotated collection there is judged by the collection's sinks, as anywhere else (the old
// engine reports nothing in this file).
#include "malterlib-actor-phase.h"
struct CE { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
template <typename T> struct TCPool { T *f_GetFirst(); };
template <typename T> struct DMibIntrusiveCollection TCFree { using value_type = T; void f_InsertLast(T *_p); };
struct CEB : CPhaseActor { DMibActorEntries(Destroy) TCPool<CE> mp_Pool; DMibActorEntriesOf(mp_Pool) TCFree<CE> mp_Free; };
CEB &fg_GetEB();
template <class T> using AT = decltype([] { struct K { static void f() { fg_GetEB().mp_Free.f_InsertLast(nullptr); } }; K::f(); return 0; });
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'operator()' is not analysed by the malterlib checks because it uses a lambda whose closure type only a template's type makes; nothing in it is verified or credited (DMibActorEntriesOf)
void q3() { (void)AT<int>{}(); }
template <class T> using AT2 = decltype([] { struct K { static void f() { CEB &r = fg_GetEB(); r.mp_Free.f_InsertLast(nullptr); } }; K::f(); return 0; });
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'operator()' is not analysed by the malterlib checks because it uses a lambda whose closure type only a template's type makes; nothing in it is verified or credited (DMibActorEntriesOf)
void q4() { (void)AT2<int>{}(); }
template <class T> using AT3 = decltype([] { ^{ fg_GetEB().mp_Free.f_InsertLast(nullptr); }(); return 0; });
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'operator()' is not analysed by the malterlib checks because it uses a lambda whose closure type only a template's type makes; nothing in it is verified or credited (DMibActorEntriesOf)
void q5() { (void)AT3<int>{}(); }
