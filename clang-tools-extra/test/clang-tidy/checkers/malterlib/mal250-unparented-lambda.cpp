// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A lambda whose closure type only a template's type makes (written in an alias template, as `decltype([] { ... })`, which is how a
// template a precompiled header instantiated looks too: clang's parent map reaches nothing of its body) is analysed like any
// other: clang's parent map is given what lies within it (ParentMapContext::addUnreachedDecl), so it is not refused as "not analysed" (p47).
// A local that ends with its scope and a view of it stored where it outlives is reported there; a clean body is clean.
// W: reported, C: clean.
#include "malterlib-actor-phase.h"
inline int *g_pKept;
template <class T> using AT = decltype([] { int L = 0; g_pKept = &L; return 0; }); // W: the address is stored
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'L' ends, or captured by a closure that leaves); keep it only in what ends no later than 'L'
void q1() { (void)AT<int>{}(); }
template <class T> using AT2 = decltype([] { int L = 0; int *pLocal = &L; return *pLocal; }); // C
void q2() { (void)AT2<int>{}(); }
template <class T> using AT3 = decltype([] { struct K { static void f() { int L = 0; g_pKept = &L; } }; K::f(); return 0; }); // W: in a local class
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where it can be read after 'L' ends, or captured by a closure that leaves); keep it only in what ends no later than 'L'
void q3() { (void)AT3<int>{}(); }
