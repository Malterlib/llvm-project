// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/p7b.cpp, U3): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// Class-type template arguments holding a function pointer or a member pointer.
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
void fg_Ok(int const *_p);
struct CM { void f_Need(DMibStaticStorage int const *_p); };
struct S { DMibStaticStorage int const *m_p = &gc_X; };
using PF = void (*)(int const *);
using PM = void (CM::*)(int const *);
struct FP { PF m_f; };
struct FPM { PM m_pm; };
struct FPD { int const *S::*m_pd; };
struct FPA { PF m_a[2]; };
struct FPN { FP m_Inner; int m_i; };
// v1: called through the template parameter object's member
template <FP V> void v1() { int L = 0; V.m_f(&L); }
template void v1<FP{&fg_Need}>(); // B
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// v2: copied into a local first
template <FP V> void v2() { int L = 0; PF f = V.m_f; f(&L); }
template void v2<FP{&fg_Need}>(); // B
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// v3: a member function pointer in a class NTTP
template <FPM V> void v3(CM &_m) { int L = 0; (_m.*V.m_pm)(&L); }
template void v3<FPM{&CM::f_Need}>(CM &); // B
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
// v4: a data member pointer in a class NTTP, written through
template <FPD V> void v4(S &_s, int const *_pF) { _s.*V.m_pd = _pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
template void v4<FPD{&S::m_p}>(S &, int const *); // B
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken he{{.*}}
// v5: an array in a class NTTP
template <FPA V> void v5(int _i) { int L = 0; V.m_a[_i](&L); }
template void v5<FPA{{&fg_Ok, &fg_Need}}>(int); // B
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// v6: nested
template <FPN V> void v6() { int L = 0; V.m_Inner.m_f(&L); }
template void v6<FPN{{&fg_Need}, 0}>(); // B
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// v7: deduced by CTAD-like auto NTTP
template <auto V> void v7() { int L = 0; V.m_f(&L); }
template void v7<FP{&fg_Need}>(); // B
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// v8: implicit instantiation from a call
void v8() { v1<FP{&fg_Need}>(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// v9: the parameter object's address escapes to a runtime pointer
template <FP V> FP const *v9() { return &V; }
void v9u() { int L = 0; v9<FP{&fg_Need}>()->m_f(&L); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
