// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -fblocks -I %S/Inputs

// A function object whose call operator is a base's is one all the same: a closure that it holds and that is only called by it is
// in place. W: reported, C: clean.
#include "malterlib-actor-phase.h"
namespace NMib::NFunction { template <typename tf_F> struct TCImplementation { void operator () (); }; template <typename t_F> struct TCFunctionMovable : TCImplementation<t_F> { TCFunctionMovable(); template <typename tf_C> TCFunctionMovable(DMibKeepsArgument tf_C &&_f) {} TCFunctionMovable(TCFunctionMovable &&); TCFunctionMovable &operator = (TCFunctionMovable &&); ~TCFunctionMovable(); }; }
using FF = NMib::NFunction::TCFunctionMovable<void ()>;
struct CEl { CEl *m_p = nullptr; int m_n = 0; }; struct CPa { CEl m_A; CEl m_B; }; inline CEl *g_p; void fg_Un(FF &_f);
void a01() { CPa L; FF f = [L]() mutable { L.m_A.m_p = &L.m_B; }; f(); } // C in the closure's own copy
void a02() { CPa L; FF f = [L]() mutable { g_p = &L.m_B; }; f(); } // W kept elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
void a03() { CPa L; FF f = [&] { L.m_A.m_p = &L.m_B; }; f(); } // C the local itself
void a04() { CPa L; FF f = [&] { g_p = &L.m_B; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can {{.*}}
void a05() { CPa L; FF f = [L]() mutable { L.m_A.m_p = &L.m_B; }; fg_Un(f); } // C (reported where it is given on, if at all)
