// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 18 (the fifth engine audit's var/p7.cpp, U3): proofs only from the specification's closed list on value
// forms, a view consumed where it is formed or reported there, pointer formation by name, every refused function of an
// annotated translation unit warned, the hand-out rule narrowed (CONTRACTS.md §2.5.0 after the fifth audit). Every
// report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// P7: a direct call through a non-type template argument or a constant member pointer verifies its argument.
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
void fg_Ok(int const *_p);
void fg_Need2(DMibStaticStorage int const *_p, int _i = 0);
struct CM { void f_Need(DMibStaticStorage int const *_p); void f_Ok(int const *_p); virtual void f_V(int const *_p); };
struct CD : CM { void f_V(DMibStaticStorage int const *_p) override; };
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_p' of 'f_V' isn't declared to point to what has static storage duration (DMibStaticStorage) as the same parameter{{.*}}
using PF = void (*)(int const *);
using PM = void (CM::*)(int const *);
// n1: an NTTP of class type holding a function pointer
struct FP { PF m_f; };
template <FP V> void n1() { int L = 0; V.m_f(&L); }
template void n1<FP{&fg_Need}>(); // B
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// n2: a lambda as NTTP (C++20: a captureless closure is a structural type)
template <auto F> void n2() { int L = 0; F(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void n2u() { n2<[](DMibStaticStorage int const *_p) { (void)_p; }>(); } // B
// n3: an NTTP reference to function
template <void (&F)(int const *)> void n3() { int L = 0; F(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void n3<fg_Need>(); // B
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// n4: a member pointer NTTP to a virtual function whose override is annotated
template <PM M> void n4(CM &_m) { int L = 0; (_m.*M)(&L); }
template void n4<&CM::f_V>(CM &); // B (CD's override is annotated; the misuse is reported at CD::f_V)
// n5: a constexpr struct member holding a member pointer
struct T5 { PM m_pm; };
constexpr T5 gc_T5{&CM::f_Need};
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
void n5(CM &_m) { int L = 0; (_m.*gc_T5.m_pm)(&L); } // B
// n6: a constant array of function pointers indexed by a variable
constexpr PF gc_A6[2] = {&fg_Ok, &fg_Need};
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void n6(int _i) { int L = 0; gc_A6[_i](&L); } // B
void n6b() { int L = 0; gc_A6[1](&L); } // B
// n7: a constexpr function returning a function pointer
constexpr PF fg_Pick(bool _b) { return _b ? &fg_Need : &fg_Ok; }
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void n7() { int L = 0; fg_Pick(true)(&L); } // B
// n8: an NTTP default
template <PF F = &fg_Need> void n8() { int L = 0; F(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void n8<>(); // B
// n9: a variable template holding a function pointer
template <typename T> constexpr PF gc_V9 = &fg_Need;
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void n9() { int L = 0; gc_V9<int>(&L); } // B
// n10: an NTTP pointer to a function with a default argument (not usable through the pointer): explicit argument
template <void (*F)(int const *, int)> void n10() { int L = 0; F(&L, 0); }
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void n10<&fg_Need2>(); // B
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a pointer to 'fg_Need2', which has a parameter declared to point to what has static storage duration (DMibStaticSto{{.*}}
// n11: a member pointer converted to a derived class's member pointer, constant
constexpr void (CD::*gc_pmD)(int const *) = &CM::f_Need;
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
void n11(CD &_d) { int L = 0; (_d.*gc_pmD)(&L); } // B
// n12: a constant member pointer through a reference to a constant
constexpr PM gc_pm12 = &CM::f_Need;
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
constexpr PM const &gc_rpm12 = gc_pm12;
void n12(CM &_m) { int L = 0; (_m.*gc_rpm12)(&L); } // B
// n13: an NTTP pack
template <PF... Fs> void n13() { int L = 0; (Fs(&L), ...); }
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void n13<&fg_Ok, &fg_Need>(); // B
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// n14: a constexpr lambda local converted to a function pointer and called
void n14() { int L = 0; constexpr PF f = [](int const *_p) { fg_Need(_p); }; f(&L); } // B (the lambda's body reports _p)
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// n15: std::integral_constant-like holder of a function pointer
template <PF F> struct IC { static constexpr PF value = F; constexpr operator PF() const { return F; } };
void n15() { int L = 0; IC<&fg_Need>::value(&L); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void n15b() { int L = 0; IC<&fg_Need>{}(&L); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
