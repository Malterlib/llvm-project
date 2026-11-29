// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 355, static-storage finding 1: the pointer-formation rule holds for
// EVERY parameter annotation whose arguments list B verifies, by one list
// (verifiedParameterAnnotation: DMibStaticStorage, DMibActorEntriesOf):
// naming a function, a member function, or a capture-less lambda converted
// to a function pointer, that has such a parameter, is reported where it is
// written, but as the callee of a direct call and in a call form the binder
// models (an actor call `Actor(&C::f, ...)`, `Actor.f_Bind<&C::f>(...)`,
// `Actor.f_BindByValue<&C::f>(...)`), whose arguments are verified at the
// call (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CPlain { int m_X = 0; };
inline CPlain g_Plain;
TCFuture<int> fg_A(DMibStaticStorage CPlain const *_p) { co_await fg_Wait(); co_return _p->m_X; }
template <class F, class... A> auto fg_Call(F f, A... a) { return f(a...); }
struct CObj { TCFuture<int> f_A(DMibStaticStorage CPlain const *_p) const { co_await fg_Wait(); co_return _p->m_X; } };
struct CApp : CActor
{
	TCFuture<int> f_Do(int _Value, DMibStaticStorage CPlain const *_p) { co_await fg_Wait(); co_return _p->m_X + _Value; }
};
void fg_Use1() { CPlain Local; auto pf = &fg_A; pf(&Local); } // W (not reported by 8fe8fa338d25): through a function pointer
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:43: warning: a pointer to 'fg_A', which has a parameter declared to point to what has static storage duration (DMibStaticSt{{.*}}
void fg_Use2() { CPlain Local; fg_Call(fg_A, &Local); } // W (not reported by 8fe8fa338d25): through a forwarding helper
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:40: warning: a pointer to 'fg_A', which has a parameter declared to point to what has static storage duration (DMibStaticSt{{.*}}
void fg_Use3() { CPlain Local; CObj O; auto pmf = &CObj::f_A; (O.*pmf)(&Local); } // W (not reported by 8fe8fa338d25): through a pointer to member
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:52: warning: a pointer to 'f_A', which has a parameter declared to point to what has static storage duration (DMibStaticSto{{.*}}
void fg_Use4() { CPlain Local; TCFuture<int> (*pf)(CPlain const *) = [](DMibStaticStorage CPlain const *_p) -> TCFuture<int> { co_await fg_Wait(); co_return _p->m_X; }; pf(&Local); } // W (not reported by 8fe8fa338d25): a capture-less lambda converted to a function pointer
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:70: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with wh{{.*}}
void fg_Use5(TCActor<CApp> const &_App) { CPlain Local; auto pf = &CApp::f_Do; _App(pf, 0, &Local); } // W (not reported by 8fe8fa338d25): an actor call through a local pointer to the member function
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:68: warning: a pointer to 'f_Do', which has a parameter declared to point to what has static storage duration (DMibStaticSt{{.*}}
void fg_Direct() { CPlain Local; fg_A(&Local); } // W: control: a direct call given what isn't static
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:39: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
void fg_DirectStatic() { fg_A(&g_Plain); } // C: a direct call given what is static
void fg_Actor(TCActor<CApp> const &_App) { CPlain Local; _App(&CApp::f_Do, 0, &Local); } // W: control: an actor call given what isn't static
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:79: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
void fg_ActorStatic(TCActor<CApp> const &_App) { _App(&CApp::f_Do, 0, &g_Plain); } // C: an actor call given what is static
void fg_Bind(TCActor<CApp> const &_App) { CPlain Local; _App.f_Bind<&CApp::f_Do>(0, &Local); } // W (not reported by 8fe8fa338d25): f_Bind given what isn't static
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:85: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
void fg_BindStatic(TCActor<CApp> const &_App) { _App.f_Bind<&CApp::f_Do>(0, &g_Plain); } // C: f_Bind given what is static
void fg_BindByValue(TCActor<CApp> const &_App) { CPlain Local; _App.f_BindByValue<&CApp::f_Do>(0, &Local); } // W (not reported by 8fe8fa338d25): f_BindByValue given what isn't static
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
