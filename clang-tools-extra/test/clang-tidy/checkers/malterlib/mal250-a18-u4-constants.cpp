// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/cst.cpp, U4): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
#include <initializer_list>
// (c) constants: a pointer formation or an annotated member's address hidden in a constant of each kind.
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
void fg_Need(DMibStaticStorage int const *_p);
void fg_Ok(int const *_p);
struct S { DMibStaticStorage int const *m_p = &gc_X; };
struct SO { S m_In; int m_i; };
using PF = void (*)(int const *);
// c1: nested structs and arrays
struct E1 { int m_k; PF m_f; }; struct T1 { E1 m_E[2]; };
constexpr T1 gc_T1{{{0, &fg_Ok}, {1, &fg_Need}}}; // B
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// c2: a union
union U2 { PF m_f; long m_l; };
constexpr U2 gc_U2{&fg_Need}; // B
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// c3: std::initializer_list backing array
std::initializer_list<PF> const gc_IL = {&fg_Ok, &fg_Need}; // B
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void c3u() { int L = 0; for (PF f : {&fg_Ok, &fg_Need}) f(&L); } // B (a runtime one too)
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// c4: a lifetime-extended temporary in a constexpr reference
constexpr E1 const &gc_rE = E1{0, &fg_Need}; // B
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// c5: a base-class subobject
struct B5 { PF m_f; }; struct D5 : B5 { int m_x; };
constexpr D5 gc_D5{{&fg_Need}, 0}; // B
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// c6: a pointer to a member of a member: SO::m_In is a member whose class has an annotated member; a member pointer to S::m_p converted
constexpr int const *S::*gc_pm6 = &S::m_p; // B (formation of a pointer to an annotated data member)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken he{{.*}}
struct DS : S {};
constexpr int const *DS::*gc_pm6b = &S::m_p; // B (converted to the derived class)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken he{{.*}}
constexpr S SO::*gc_pm6c = &SO::m_In; // C? (a pointer to the member holding the annotated member: writes through it assign a whole S, verified by S's construction)
// c7: an address with an offset into an array of function pointers
constexpr PF gc_A7[2] = {&fg_Ok, &fg_Need}; // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
constexpr PF const *gc_p7 = gc_A7 + 1; // (the formation is in gc_A7)
// c8: constinit thread_local
constinit thread_local PF t_f8 = &fg_Need; // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// c9: a template variable's instantiation
template <typename T> constexpr PF gc_tf9 = &fg_Need;
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void c9u() { int L = 0; gc_tf9<int>(&L); } // B
// c10: a lambda's constexpr capture: a constexpr local used (not odr-used) inside a lambda
void c10() { constexpr PF f = &fg_Need; [] { int L = 0; f(&L); }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// c11: a view of an annotated GLOBAL slot in a constant
int const **const gc_pp11 = &g_p; // B (a mutable view of g_p kept in a global)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c11u(int const *_pF) { *gc_pp11 = _pF; } // the write
constexpr int const **gc_cpp11 = &g_p; // B
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
struct H11 { int const **m_pp; };
constexpr H11 gc_H11{&g_p}; // B
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
constexpr int const **gc_A11[1] = {&g_p}; // B
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// c12: an NTTP view of an annotated slot
template <int const **PP> void c12(int const *_pF) { *PP = _pF; }
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
template void c12<&g_p>(int const *); // B
// c13: a static constexpr data member holding a formation, in a class template, instantiated
template <typename T> struct C13 { static constexpr PF sc_f = &fg_Need; };
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void c13u() { int L = 0; C13<int>::sc_f(&L); } // B
// c14: a constexpr local array of member pointers to annotated data
void c14(S &_s, int const *_pF) { constexpr int const *S::*a[1] = {&S::m_p}; _s.*a[0] = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: a pointer to 'm_p', a member declared to point to what has s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:89: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
// c15: a pointer to an annotated member of a member, through offsetof-like arithmetic in a constant
constexpr int const **gc_p15 = &g_p + 0; // B
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// c16: an annotated member's address in a global's constant initializer
S g_S16;
int const **const gc_p16 = &g_S16.m_p; // B
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// c17: a constexpr function's result holding a function pointer
constexpr E1 fg_E17() { return {0, &fg_Need}; } // B? formed in the function's body (reported there)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
constexpr E1 gc_E17 = fg_E17();
