// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.0.3: a pointer to a function with an annotated parameter
// is reported where it is formed when its value reaches anything but the
// target slot of an actor call the binder models: the member function given
// to the binder in another block than where it is named is not reported; one
// the binder doesn't model (through a conditional, held in a local), given to
// a function, or called through is; one never used isn't.
#include "malterlib-bound-call-composition.h"
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
int g_X;
int const *fg_Plain();
struct CApp : public CActor { TCFuture<int> f_Do(DMibStaticStorage int const *_p) { co_await fg_Wait(); co_return 0; } };
void fg_Need(DMibStaticStorage int const *_p);
TCFuture<int> fg_Direct(TCActor<CApp> App) { int Local = 0; co_await App(&CApp::f_Do, &Local); co_return 0; }
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
TCFuture<int> fg_OtherBlock(TCActor<CApp> App) { co_await App(&CApp::f_Do, fg_Plain()); co_return 0; }
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
TCFuture<int> fg_OtherBlock2(TCActor<CApp> App) { co_await App(&CApp::f_Do, (co_await fg_Wait(), &g_X)); co_return 0; }
TCFuture<int> fg_Conditional(TCActor<CApp> App, bool b) { int Local = 0; co_await App(b ? &CApp::f_Do : &CApp::f_Do, &Local); co_return 0; }
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: a pointer to 'f_Do', which has a parameter declared to point to what has static storage duration (DMibStaticStorage{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:106: warning: a pointer to 'f_Do', which has a parameter declared to point to what has static storage duration (DMibStaticStorage{{.*}}
TCFuture<int> fg_LocalHolds(TCActor<CApp> App) { int Local = 0; auto pF = &CApp::f_Do; co_await App(pF, &Local); co_return 0; }
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: a pointer to 'f_Do', which has a parameter declared to point to what has static storage duration (DMibStaticStorage{{.*}}
template <typename F> void fg_Run(F f);
void fg_Escape() { fg_Run(fg_Need); }
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void fg_Indirect() { auto p = &fg_Need; int Local = 0; p(&Local); }
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void fg_Discard() { auto p = &fg_Need; (void)p; }
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
