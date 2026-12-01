// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/rb3.cpp, U5): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// Implicit callees with an annotated parameter: verified (unrefused) and warned (refused)?
#pragma clang diagnostic ignored "-Wvla-cxx-extension"
inline constexpr int gc_X = 1;
struct P13 { static void *operator new(__SIZE_TYPE__ _n, DMibStaticStorage int const *_p); static void operator delete(void *); };
struct P13a { static void *operator new[](__SIZE_TYPE__ _n, DMibStaticStorage int const *_p); static void operator delete[](void *); };
struct CR { int m_i; };
int *begin(DMibStaticStorage CR const &_r);
int *end(DMibStaticStorage CR const &_r);
struct CT { int m_a; int m_b; };
template <__SIZE_TYPE__ I> int get(DMibStaticStorage CT const &_t);
namespace std { template <typename T> struct tuple_size; template <__SIZE_TYPE__ I, typename T> struct tuple_element; }
template <> struct std::tuple_size<CT> { static constexpr __SIZE_TYPE__ value = 2; };
template <__SIZE_TYPE__ I> struct std::tuple_element<I, CT> { using type = int; };
struct CC { operator int() const; };
int fg_Conv(DMibStaticStorage CC const &_c) { return _c; }
// unrefused
void j1() { int L = 0; delete new (&L) P13; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void j2() { int L = 0; delete[] new (&L) P13a[2]; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void j3() { CR r{0}; for (int x : r) (void)x; } // B (begin/end given a local)
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_r' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void j4() { CT t{1, 2}; auto [a, b] = t; (void)a; (void)b; } // B (get given a local)
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_t' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: '_t' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// refused
void k1(int _n) { int L = 0; int V[_n]; (void)V; delete new (&L) P13; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'k1' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
void k2(int _n) { int L = 0; int V[_n]; (void)V; delete[] new (&L) P13a[2]; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'k2' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
void k3(int _n) { int V[_n]; (void)V; CR r{0}; for (int x : r) (void)x; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'k3' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
void k4(int _n) { int V[_n]; (void)V; CT t{1, 2}; auto [a, b] = t; (void)a; (void)b; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'k4' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
