// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 3 (F3, the fourth engine audit's var/a3.cpp): functions and members designated by constants,
// in aggregates, templates, defaults and variable templates; each formation reported once, where it is written.
#include "malterlib-actor-phase.h"
// Attack 3: pointer formation of functions with a DMibStaticStorage parameter.
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
void fg_Need(double);
using FNeed = void (*)(int const *);
struct CInner { FNeed m_f; };
struct COuter { int m_i; CInner m_In; };
struct CM { void f_Need(DMibStaticStorage int const *_p); virtual void f_V(DMibStaticStorage int const *_p); };
struct CD : CM { void f_V(DMibStaticStorage int const *_p) override; };
extern "C" void fg_CCallback(DMibStaticStorage int const *_p);
extern "C" int c_setopt(void *_h, int _Opt, ...);
template <FNeed tf_f> struct TCHolder { static constexpr FNeed mc_f = tf_f; };
template <auto tf_f> void fg_CallNTTP(int const *_p) { tf_f(_p); }
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// a function nested two deep in a constant-evaluated aggregate
void f1() { int Local = 0; static constexpr COuter s_O{1, {&fg_Need}}; s_O.m_In.m_f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
constexpr COuter gc_O{1, {&fg_Need}}; // B namespace scope
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void f2() { int Local = 0; gc_O.m_In.m_f(&Local); }
// NTTP used only in a static constexpr member
void f3() { int Local = 0; TCHolder<&fg_Need>::mc_f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// overloaded function resolved by a cast
void f4() { int Local = 0; auto f = static_cast<FNeed>(&fg_Need); f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void f5() { int Local = 0; auto f = (FNeed)fg_Need; f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// member function pointer in a constexpr table called through .*
struct CEntry { void (CM::*m_pf)(int const *); };
constexpr CEntry gc_Table[] = {{&CM::f_Need}}; // B
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
void f6(CM &_M) { int Local = 0; (_M.*gc_Table[0].m_pf)(&Local); }
void f7(CM &_M) { int Local = 0; static constexpr void (CM::*s_pf)(int const *) = &CM::f_Need; (_M.*s_pf)(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
// virtual called non-virtually through a base
void f8(CD &_D) { int Local = 0; _D.CM::f_V(&Local); } // B direct call: argument verified
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// extern "C" callback handed to a C API (variadic)
void f9(void *_h) { (void)c_setopt(_h, 1, &fg_CCallback); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to 'fg_CCallback', which has a parameter declared to point to what has static storage duration (DMibStati{{.*}}
void f10(void *_h) { (void)c_setopt(_h, 1, fg_CCallback); } // B decay without &
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to 'fg_CCallback', which has a parameter declared to point to what has static storage duration (DMibStati{{.*}}
// decltype(&f)
void f11() { decltype(&fg_CCallback) f = nullptr; (void)f; } // C unevaluated
void f12() { int Local = 0; decltype(&fg_CCallback) f = &fg_CCallback; f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: a pointer to 'fg_CCallback', which has a parameter declared to point to what has static storage duration (DMibStati{{.*}}
// unevaluated
void f13() { (void)sizeof(&fg_CCallback); (void)noexcept(fg_CCallback(nullptr)); } // C
// NTTP call (direct)
void f14() { int Local = 0; fg_CallNTTP<&fg_CCallback>(&Local); } // B? NTTP call: argument not verified at the call site (old treats NTTP as direct)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to 'fg_CCallback', which has a parameter declared to point to what has static storage duration (DMibStati{{.*}}
// function reference
void f15() { int Local = 0; void (&r)(int const *) = fg_CCallback; r(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: a pointer to 'fg_CCallback', which has a parameter declared to point to what has static storage duration (DMibStati{{.*}}
// lambda conversion inside a constant aggregate two deep
constexpr COuter gc_O2{1, {[](DMibStaticStorage int const *_p) { (void)_p; }}}; // B
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
// a static member function in a constant array, called through it
struct CS { static void fs_Need(DMibStaticStorage int const *_p); };
void f16() { int Local = 0; static FNeed const s_A[] = {&CS::fs_Need}; s_A[0](&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: a pointer to 'fs_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// a function template specialization address
template <typename T> void fg_NeedT(DMibStaticStorage T const *_p);
void f17() { int Local = 0; auto f = &fg_NeedT<int>; f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: a pointer to 'fg_NeedT<int>', which has a parameter declared to point to what has static storage duration (DMibStat{{.*}}
// formation in a default argument
void fg_WithDefault(FNeed _f = &fg_CCallback);
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: a pointer to 'fg_CCallback', which has a parameter declared to point to what has static storage duration (DMibStati{{.*}}
void f18() { fg_WithDefault(); } // B at the default
// address in a template argument default
template <FNeed tf_f = &fg_CCallback> void fg_CallDef(int const *_p) { tf_f(_p); }
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: a pointer to 'fg_CCallback', which has a parameter declared to point to what has static storage duration (DMibStati{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:77: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void f19() { int Local = 0; fg_CallDef(&Local); } // B
// pointer to a function with an annotated parameter in a variable template
template <typename T> constexpr FNeed gc_fVT = &fg_CCallback;
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: a pointer to 'fg_CCallback', which has a parameter declared to point to what has static storage duration (DMibStati{{.*}}
void f20() { int Local = 0; gc_fVT<int>(&Local); } // B
// in a requires-expression / if constexpr discarded statement
void f21() { if constexpr (false) { FNeed f = &fg_CCallback; (void)f; } } // C discarded
