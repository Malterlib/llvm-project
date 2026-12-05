// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/cst2.cpp, U4): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
#include <initializer_list>
// (c) more: initializer_list backing arrays and lifetime-extended temporaries in constant initializers, with a call through them.
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
void fg_Ok(int const *_p);
struct S { DMibStaticStorage int const *m_p = &gc_X; };
using PF = void (*)(int const *);
struct E1 { int m_k; PF m_f; };
struct EM { int const *S::*m_pm; };
std::initializer_list<PF> const gc_IL = {&fg_Ok, &fg_Need};
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void l1() { int L = 0; gc_IL.begin()[1](&L); } // B
constexpr E1 const &gc_rE = E1{0, &fg_Need};
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void l2() { int L = 0; gc_rE.m_f(&L); } // B
void l3() { int L = 0; static E1 const &s_r = E1{0, &fg_Need}; s_r.m_f(&L); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void l4() { int L = 0; static std::initializer_list<PF> const s_IL = {&fg_Need}; s_IL.begin()[0](&L); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
constexpr EM const &gc_rEM = EM{&S::m_p};
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken he{{.*}}
void l5(S &_s, int const *_pF) { _s.*gc_rEM.m_pm = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
std::initializer_list<EM> const gc_ILM = {EM{&S::m_p}};
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken he{{.*}}
void l6(S &_s, int const *_pF) { _s.*(gc_ILM.begin()->m_pm) = _pF; } // B
E1 const &&gc_rrE = E1{0, &fg_Need};
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void l7() { int L = 0; gc_rrE.m_f(&L); } // B
PF const &gc_rf = &fg_Need; // a reference to a temporary function pointer
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void l8() { int L = 0; gc_rf(&L); } // B
