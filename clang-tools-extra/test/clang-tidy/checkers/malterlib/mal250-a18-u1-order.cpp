// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/p1o.cpp, U1): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// P1: evaluation order. Function arguments are indeterminately sequenced; a call's evaluation doesn't interleave.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
int fg_NeedI(DMibStaticStorage int const *_p);
void fg_Two(int, int);
void fg_Three(int const *, int);
struct CR { CR(int, int); };
struct CA { void operator()(int, int); int operator+(int); };
struct CN { DMibStaticStorage int const *m_p; int m_i; };
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initi{{.*}}
CN fg_MakeN(DMibStaticStorage int const *_p, int);
// o1: two arguments, the second sets p in an in-place lambda
void o1() { int L = 0; int const *p = &gc_X; fg_Two(fg_NeedI(p), [&] { p = &L; return 0; }()); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// o2: binary +: the two calls are indeterminately sequenced
int o2() { int L = 0; int const *p = &gc_X; return fg_NeedI(p) + [&] { p = &L; return 0; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// o3: a constructor call with parentheses (indeterminate), against braces (left to right)
void o3() { int L = 0; int const *p = &gc_X; CR r(fg_NeedI(p), (p = &L, 0)); (void)r; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void o3b() { int L = 0; int const *p = &gc_X; CR r{fg_NeedI(p), (p = &L, 0)}; (void)r; } // C braces are sequenced
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// o4: the argument is the pointer itself, given to an annotated parameter; the other argument sets it
void o4() { int L = 0; int const *p = &gc_X; (void)fg_MakeN(p, (p = &L, 0)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// o5: the annotated argument read after an assignment in an earlier argument (clang's order left to right): reported
void o5() { int L = 0; int const *p = &gc_X; (void)fg_MakeN((p = &L, p), 0); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// o6: an operator call on a class: operands indeterminately sequenced
void o6() { int L = 0; int const *p = &gc_X; CA a; a(fg_NeedI(p), (p = &L, 0)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// o7: the subscript operator a[b] (C++17: a before b) and the shift operators are sequenced: control
void o7() { int L = 0; int const *p = &gc_X; int A[2] = {}; A[fg_NeedI(p) & 1] = (p = &L, 0); } // C? E1 = E2: right first, so p = &L before fg_NeedI(p): B
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// o8: the call's callee expression is sequenced before the arguments (C++17)
void o8() { int L = 0; int const *p = &gc_X; ((void)(p = &L), fg_Need)(p); } // B (sequenced: always &L) reported by both?
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// o9: assignment E1 = E2: E2 is sequenced before E1 (C++17)
void o9() { int L = 0; int const *p = &gc_X; int const *q = nullptr; (fg_NeedI(p), q) = (p = &L); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// o10: aggregate member initialization by parentheses (sequenced left to right: C++20 paren-init is sequenced)
void o10() { int L = 0; int const *p = &gc_X; CN n(p, (p = &L, 0)); (void)n; } // C
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// o11: an annotated field given by a designated initializer after an argument that sets p
void o11() { int L = 0; int const *p = &gc_X; fg_Three(nullptr, fg_NeedI(p) + [&] { p = &L; return 0; }()); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// o12: argument order with new
struct CPN { CPN(int, int); };
void o12() { int L = 0; int const *p = &gc_X; delete new CPN(fg_NeedI(p), (p = &L, 0)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
