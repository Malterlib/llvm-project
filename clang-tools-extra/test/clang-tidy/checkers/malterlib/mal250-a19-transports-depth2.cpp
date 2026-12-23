// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// Assignment 19, Part B: the kind of FINDING transports.py found at depth two, fixed in one place (the hand-out rule's
// cross-root question, FlowEngine): a closure made while its object is under initialization whose root, or the root of
// a closure it makes (a block too), names a member without its value in any form a read can take (a conditional of
// places, a reference bound to it) is reported where it is made.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
void fg_Need(DMibStaticStorage TV _p);
bool fg_B();
template <typename F> auto fg_CallF(F _f) { return _f(); }
struct S1 { int m_i; DMibStaticStorage TV m_p = &gc_C; S1() : m_i(({ auto l = [&] { fg_Need((fg_B() ? m_p : m_p)); }; l(); 0; })) {} }; // B read through a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value, so it hol{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
struct S2 { int m_i; DMibStaticStorage TV m_p = &gc_C; S2() : m_i(({ auto l = [&] { fg_Need((fg_B() ? m_p : g_p)); }; l(); 0; })) {} }; // B
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value, so it hol{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
struct S3 { int m_i; DMibStaticStorage TV m_p = &gc_C; S3() : m_i(({ fg_CallF([&] { fg_Need([](TV const &a) { return a; }(m_p)); return 0; }); 0; })) {} }; // B read through a reference parameter
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct S4 { int m_i; DMibStaticStorage TV m_p = &gc_C; S4() : m_i(({ TCFunction<void ()> f = [&] { ^{ fg_Need(m_p); }(); }; f(); 0; })) {} }; // B read in a block the closure makes
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct S5 { DMibStaticStorage TV m_pEarly = &gc_C; int m_i; DMibStaticStorage TV m_p = &gc_C; S5() : m_i(({ auto l = [&] { fg_Need((fg_B() ? m_pEarly : g_p)); }; l(); 0; })) {} }; // C
