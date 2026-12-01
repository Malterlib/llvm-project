// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/p3d.cpp, U2): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// Which roots lose the view through a by-copy capture of a spliced lambda.
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
struct S { DMibStaticStorage int const *m_p = &gc_X; };
S g_S;
namespace N { DMibStaticStorage int const *g_q = &gc_X; }
struct CS { DMibStaticStorage static int const *ms_p; void f(int const *_pF); DMibStaticStorage int const *m_p = &gc_X; };
void h1(int const *_pF) { int const **pp = &g_p; [pp, _pF] { *pp = _pF; }(); } // B global
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void h2(int const *_pF) { int const **pp = &g_S.m_p; [pp, _pF] { *pp = _pF; }(); } // B member of a global
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void h3(int const *_pF) { int const **pp = &N::g_q; [pp, _pF] { *pp = _pF; }(); } // B namespace global
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void h4(int const *_pF) { int const **pp = &CS::ms_p; [pp, _pF] { *pp = _pF; }(); } // B static member
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'ms_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here w{{.*}}
void h5(int const *_pF) { DMibStaticStorage static int const *s_p = &gc_X; int const **pp = &s_p; [pp, _pF] { *pp = _pF; }(); } // B static local
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 's_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void h6(int const *_pF) { DMibStaticStorage int const *p = &gc_X; int const **pp = &p; [pp, _pF] { *pp = _pF; }(); } // B annotated local
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void h7(S &_s, int const *_pF) { int const **pp = &_s.m_p; [pp, _pF] { *pp = _pF; }(); } // B parameter's referent
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void CS::f(int const *_pF) { int const **pp = &m_p; [pp, _pF] { *pp = _pF; }(); } // B this
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void h8(DMibStaticStorage int const *_pA, int const *_pF) { int const **pp = &_pA; [pp, _pF] { *pp = _pF; }(); } // B parameter
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void h9(int const *_pF) { [pp = &g_S.m_p, _pF] { *pp = _pF; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void h10(S &_s, int const *_pF) { [pp = &_s.m_p, _pF] { *pp = _pF; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void h11(int const *_pF) { S s; int const **pp = &s.m_p; [pp, _pF] { *pp = _pF; }(); } // B local object
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
