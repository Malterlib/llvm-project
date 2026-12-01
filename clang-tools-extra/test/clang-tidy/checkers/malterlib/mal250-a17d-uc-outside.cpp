// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, U-C (the third engine audit): handing out an object that doesn't have its value yet is a read of
// it: a reference or pointer to it, or `this`, bound to a by-reference or pointer parameter, or captured by a closure
// that isn't spliced, while an annotated member of it hasn't been given its value, reports that member there.
#include "malterlib-actor-phase.h"
// Mechanism 3d: a lambda root reading an object under construction, outside constructors.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
template <typename F> int fg_Call(F &&_f) { return _f(); }
struct P { int m_i; DMibStaticStorage int const *m_p = nullptr; };
void o1() { P s{.m_i = fg_Call([&] { fg_Need(s.m_p); return 0; }), .m_p = &gc_X}; (void)s; } // B s.m_p read before it is given
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
void o2() { P s{.m_i = [&] { fg_Need(s.m_p); return 0; }(), .m_p = &gc_X}; (void)s; } // B control: in place
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void o3() { TCFuture<int> f; P s{.m_i = ((f = [&]() -> TCFuture<int> { fg_Need(s.m_p); co_return 0; }()), 0), .m_p = &gc_X}; (void)s; } // B coroutine lambda in place
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
struct CDmiLam { int m_i = fg_Call([this] { fg_Need(m_p); return 0; }); DMibStaticStorage int const *m_p = &gc_X; }; // B DMI lambda given to a call
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value{{.*}}
void o4() { CDmiLam c; (void)c; }
