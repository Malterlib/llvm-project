// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, U-B (the third engine audit): a pointer formation is every function value in the IR that isn't
// the callee of a direct call or the binder's target, found by scanning operands (constants included); a lambda's
// conversion to a function pointer gives the function value of its call operator, in a constant initializer too.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
// The binder's target named at the call is no formation; through a local or a conditional it is (the stated limit).
using namespace NMib::NConcurrency;
int g_X;
void fg_Need(DMibStaticStorage int const *_p);
using FNeed = void (*)(int const *);
using FPlain = void (*)(int const *);
struct CApp : CActor { TCFuture<int> f_Do(DMibStaticStorage int const *_p); };
TCFuture<int> fg_Named(TCActor<CApp> App) { co_await App(&CApp::f_Do, &g_X); co_return 0; } // C
TCFuture<int> fg_Local(TCActor<CApp> App) { auto pM = &CApp::f_Do; co_await App(pM, &g_X); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: a pointer to 'f_Do', which has a parameter declared to point to what has static storage duration (DMibStaticStorage{{.*}}
TCFuture<int> fg_Cond(TCActor<CApp> App, bool _b) { co_await App(_b ? &CApp::f_Do : &CApp::f_Do, &g_X); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: a pointer to 'f_Do', which has a parameter declared to point to what has static storage duration (DMibStaticStorage{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:85: warning: a pointer to 'f_Do', which has a parameter declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void fg_Direct() { fg_Need(&g_X); } // C a direct call
void fg_Unused() { auto p = &fg_Need; (void)p; } // W every function value is a formation
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void fg_Plain() { FPlain f = [](int const *_p) { (void)_p; }; f(nullptr); } // C no annotated parameter
void fg_Generic() { int Local = 0; FNeed f = [](DMibStaticStorage auto const *_p) { (void)_p; }; f(&Local); } // W generic lambda
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void fg_GenericStatic() { int Local = 0; static FNeed s_f = [](DMibStaticStorage auto const *_p) { (void)_p; }; s_f(&Local); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void fg_InPlace() { [](DMibStaticStorage int const *_p) { (void)_p; }(&g_X); } // C called directly
