// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 19 item 1 (CONTRACTS.md §2.5.0, after the sixth audit, F1): a store through the result of a recognised
// move or forward (`fg_Forward<T &>(p) = v`, `std::forward`) is a store into what the argument names: it counts among
// the local's stores (the all-stores rule) and so for every sink the local is given to. The sixth audit's k1b and k1g.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
namespace std
{
	template <typename T> struct remove_reference { using type = T; };
	template <typename T> struct remove_reference<T &> { using type = T; };
	template <typename T> struct remove_reference<T &&> { using type = T; };
	template <typename T> constexpr T &&forward(typename remove_reference<T>::type &_v) noexcept { return static_cast<T &&>(_v); }
	template <typename T> constexpr typename remove_reference<T>::type &&move(T &&_v) noexcept { return static_cast<typename remove_reference<T>::type &&>(_v); }
	template <typename T> constexpr T *addressof(T &_v) noexcept { return __builtin_addressof(_v); }
}
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
void fg_Need(DMibStaticStorage int const *_p);
int const *fg_Id(int const *_p);
struct SP { int const *m; };
struct CS { DMibStaticStorage int const *m_p = nullptr; };
void b01() { int L = 0; int const *p = &gc_X; std::forward<int const *&>(p) = &L; fg_Need(p); } // B std::forward
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b02() { int L = 0; int const *p = &gc_X; fg_Forward<int const *&>(fg_Forward<int const *&>(p)) = &L; fg_Need(p); } // B nested forward
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b03() { int L = 0; int const *p = &gc_X; ++fg_Forward<int const *&>(p); fg_Need(p); (void)L; } // C stepped (UB past end)
void b04() { int const *p = &gc_X; fg_Forward<int const *&>(p) = fg_Id(p); fg_Need(p); } // B call result through forward
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b05(bool _b) { int L = 0; int const *p = &gc_X; int const *q = &gc_X; fg_Forward<int const *&>(_b ? p : q) = &L; fg_Need(q); } // B forward of conditional
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b06() { int L = 0; int const *p = &gc_X; fg_Forward<int const *&>(p) += &L - &L; fg_Need(p); } // C
void b07() { int L = 0; int const *a[2] = {&gc_X, &gc_X}; fg_Forward<int const *&>(a[0]) = &L; fg_Need(a[0]); } // B array element through forward
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b08() { int L = 0; SP s{&gc_X}; fg_Forward<SP &>(s).m = &L; fg_Need(s.m); } // B struct member through forward
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b09() { int L = 0; int const *p = &gc_X; int const *(&f)(int const *) = fg_Id; (void)f; fg_Forward<int const *&>(p) = &L; fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b10() { int L = 0; int const *p = &gc_X; (fg_Forward<int const *&>(p)) = &L; fg_Need(p); } // B parenthesized
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b11() { int L = 0; int const *p = &gc_X; static_cast<int const *&>(fg_Forward<int const *&>(p)) = &L; fg_Need(p); } // B cast of forward
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b12() { int L = 0; int const *p = &gc_X; *&fg_Forward<int const *&>(p) = &L; fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b13() { int L = 0; int const *p = &gc_X; *std::addressof(p) = &L; fg_Need(p); } // B addressof call
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b14() { int L = 0; int const *p = &gc_X; [&]() -> decltype(auto) { return fg_Forward<int const *&>(p); }() = &L; fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b15() { int L = 0; int const *p = &gc_X; (fg_Forward<int const *&>(p) = &gc_X) = &L; fg_Need(p); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b16() { int const *p = &gc_X; int const *q = fg_Id(&gc_X); fg_Forward<int const *&>(p) = q; fg_Need(p); } // B through another local
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void b17() { int L = 0; int const *p = &gc_X; int const *q = &gc_X; fg_Forward<int const *&>(q) = &L; p = q; fg_Need(p); } // B q unproven via forward
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void h01() { int L = 0; int const *q = &L; fg_Need(fg_Move(q)); } // B xvalue read
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void h02() { int L = 0; int const *q = &L; fg_Need(static_cast<int const *&&>(q)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void h03() { int L = 0; int const *q = &gc_X; fg_Forward<int const *&>(q) = &L; fg_Need(fg_Forward<int const *&>(q)); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void h04() { int L = 0; int const *q = &gc_X; fg_Forward<int const *&>(q) = &L; CS s; s.m_p = q; (void)s; } // B into an annotated member
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void h05() { int L = 0; int const *q = &gc_X; fg_Forward<int const *&>(q) = &L; g_p = q; } // B into an annotated global
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void h06(int const *_pF) { int const *q = &gc_X; fg_Forward<int const *&>(q) = _pF; g_p = q; } // B a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void h07() { int L = 0; int const *q = &gc_X; static_cast<int const *&>(q) = &L; g_p = q; } // B (k1a b07 was reported: control)
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
int const *h08() { int L = 0; int const *q = &gc_X; fg_Forward<int const *&>(q) = &L; return q; } // C (unannotated result)
DMibStaticStorage int const *h09() { static int s = 0; int const *q = &gc_X; fg_Forward<int const *&>(q) = &s; return q; } // C (static local)
DMibStaticStorage int const *h10(int const *_pF) { int const *q = &gc_X; fg_Forward<int const *&>(q) = _pF; return q; } // B annotated result
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'h10' is declared to give what has static storage duration (DMibStaticStorage), but what it returns here may not; r{{.*}}
void h11() { int L = 0; int const *q = &gc_X; fg_Forward<int const *&>(q) = &L; DMibStaticStorage int const *r = q; (void)r; } // B annotated local
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'r' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
