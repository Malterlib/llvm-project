// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, U-B (the third engine audit): a pointer formation is every function value in the IR that isn't
// the callee of a direct call or the binder's target, found by scanning operands (constants included); a lambda's
// conversion to a function pointer gives the function value of its call operator, in a constant initializer too.
#include "malterlib-actor-phase.h"
// Mechanism 4b: a capture-less lambda with an annotated parameter converted to a function pointer in static storage.
using FNeed = void (*)(int const *);
void j1() { int Local = 0; static FNeed s_f = [](DMibStaticStorage int const *_p) { (void)_p; }; s_f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void j2() { int Local = 0; thread_local FNeed t_f = [](DMibStaticStorage int const *_p) { (void)_p; }; t_f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void j3() { int Local = 0; static FNeed const s_f = [](DMibStaticStorage int const *_p) { (void)_p; }; s_f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void j4() { int Local = 0; static constexpr FNeed s_f = [](DMibStaticStorage int const *_p) { (void)_p; }; s_f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:108: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void j5() { int Local = 0; constexpr FNeed c_f = [](DMibStaticStorage int const *_p) { (void)_p; }; c_f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:101: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
FNeed g_f = [](DMibStaticStorage int const *_p) { (void)_p; }; // B namespace scope
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
inline FNeed g_fi = [](DMibStaticStorage int const *_p) { (void)_p; }; // B
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
struct CS { static inline FNeed ms_f = [](DMibStaticStorage int const *_p) { (void)_p; }; }; // B
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void j6() { int Local = 0; static FNeed s_f = +[](DMibStaticStorage int const *_p) { (void)_p; }; s_f(&Local); } // B unary plus
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void j7() { int Local = 0; static auto s_l = [](DMibStaticStorage int const *_p) { (void)_p; }; static FNeed s_f = s_l; s_f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:116: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void j8() { int Local = 0; static FNeed s_f = static_cast<FNeed>([](DMibStaticStorage int const *_p) { (void)_p; }); s_f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void j9() { int Local = 0; static FNeed s_a[] = {[](DMibStaticStorage int const *_p) { (void)_p; }}; s_a[0](&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
struct CT { FNeed m_f; };
void j10() { int Local = 0; static CT s_t{[](DMibStaticStorage int const *_p) { (void)_p; }}; s_t.m_f(&Local); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void j11() { int Local = 0; FNeed f = [](DMibStaticStorage int const *_p) { (void)_p; }; f(&Local); } // B control: automatic
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
