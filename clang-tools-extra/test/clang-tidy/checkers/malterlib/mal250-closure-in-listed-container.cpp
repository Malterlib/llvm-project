// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A closure stored into what only holds it (R265): a container, an array and a function type of the configuration. r06 known false.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
#ifndef DMibSharedPart
#define DMibSharedPart [[clang::annotate("malterlib-shared-part")]]
#define DMibEntryView [[clang::annotate("malterlib-entry-view")]]
#endif
struct CLock { CLock(); CLock(CLock const &); ~CLock(); void f_Use() const; int m_n; };
using FF = NMib::NFunction::TCFunction<void ()>; using NMib::NContainer::TCVector; using NMib::NContainer::TCMap; struct SP { FF m_f; }; template <typename T> struct TMy { T &operator [] (int); };
struct CVs : TCVector<FF> {};
void r01() { CLock L; TCVector<FF> B; B[0] = [&] { L.f_Use(); }; B[0](); } // C
void r02() { CLock L; TCMap<int, FF> B; B[0] = [&] { L.f_Use(); }; B[0](); } // C
void r03() { CLock L; TCMap<int, TCVector<FF>> B; B[0][1] = [&] { L.f_Use(); }; B[0][1](); } // C
void r04() { CLock L; FF B[2]; B[0] = [&] { L.f_Use(); }; B[0](); } // C
void r05() { CLock L; TCVector<FF> B[2]; B[0][1] = [&] { L.f_Use(); }; B[0][1](); } // C
void r06() { CLock L; FF B[2] = {[&] { L.f_Use(); }, FF()}; B[0](); } // known false
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void r07() { CLock L; SP B[2]; B[0].m_f = [&] { L.f_Use(); }; B[0].m_f(); } // W a class
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void r08() { CLock L; TCVector<SP> B; B[0].m_f = [&] { L.f_Use(); }; B[0].m_f(); } // W a class
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void r09() { CLock L; TMy<FF> B; B[0] = [&] { L.f_Use(); }; B[0](); } // W a class not listed
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void r10() { CLock L; CVs B; B[0] = [&] { L.f_Use(); }; B[0](); } // W derived
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void r11() { CLock L; SP B; B.m_f = [&] { L.f_Use(); }; B.m_f(); } // a member of a local
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void r12() { CLock L; TCMap<int, FF> B; B[0] = B[1] = [&] { L.f_Use(); }; B[0](); } // C
void fg_RunAll(DMibRunsHeldFunctionsInPlace TCMap<int, FF> &_Map);
void r13() { CLock L; TCMap<int, FF> B; B[0] = [&] { L.f_Use(); }; fg_RunAll(B); } // C given to what runs them
void r14() { CLock L; TCMap<int, FF> B; auto f = [&] { L.f_Use(); }; B[0] = f; fg_RunAll(B); } // C by name
void r15() { CLock L; TCMap<int, FF> B; B[0] = [&] { L.f_Use(); }; auto k = [&] { fg_RunAll(B); }; k(); } // C in a closure in place
inline TCMap<int, FF> g_Map; void r16() { CLock L; TCMap<int, FF> B; B[0] = [&] { L.f_Use(); }; g_Map = B; } // W copied out
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
