// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A name bound to a part of a local is another name of that local (DEFINITION-2 2.2.1, 2.2.4, 7.5.3): a structured binding by
// reference, the element of a range-for, a reference to an array, a pointer to member applied to it. What is kept through it is
// kept of the local. (The function was not solved when it formed no other view of a local.)
#include "malterlib-actor-phase.h"
template <typename T> inline T g_k{};
struct CD { int m_V = 0; int m_A[4]; };
struct CDer : CD { };
struct CVec { CVec(); ~CVec(); DMibReturnsPart() int *begin(); DMibReturnsPart() int *end(); DMibOwnedPart int *m_p; };
inline int const *g = nullptr;
inline CVec g_Vec;
inline CD g_D;
void fg_Keep(DMibKeepsArgument int const &_r);
void f_1() { int B[4]; for (int &v : B) g = &v; } // W 'B'
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'B' ends with its scope
void f_2() { CD L; auto &[v, a] = L; g = &v; } // W 'L'
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope
void f_3() { CD L; auto &[v, a] = L; g = a; } // W 'L' a bound array
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope
void f_4(int CD::*_pm) { CD L; g = &(L.*_pm); } // W 'L'
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope
void f_5() { int B[4]; int (&R)[4] = B; g = &R[0]; } // W 'B'
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'B' ends with its scope
void f_6() { int B[8]; auto &rB = B; g = rB; } // W 'B'
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'B' ends with its scope
void f_7() { CDer L; auto &[v, a] = L; g = &v; } // W 'L' the members of a base
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope
void f_8() { CD L; auto &[v, a] = L; fg_Keep(v); } // W 'L' given to what keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope
void f_9() { CD A[2]; for (auto &[v, a] : A) g = &v; } // W 'A' both
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'A' ends with its scope
void f_10() { int B[2][2]; for (auto &r : B) for (int &v : r) g = &v; } // W 'B' nested
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'B' ends with its scope
void f_11() { CD L; auto [v, a] = L; g = &v; } // W a part of the hidden copy
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '[v
void f_12() { int B[4]; for (int v : B) g = &v; } // W 'v' the loop's own copy
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'v' ends with its scope
void f_13() { CD L; for (int &v : L.m_A) g = &v; } // W 'L'
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope
void f_14() { int B[4]; for (int const &v : B) { int const &w = v; g = &w; } } // W 'B' through two names
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'B' ends with its scope
void f_15() { int B[4]; for (auto it = B; it != B + 4; ++it) g = it; } // W 'B' stepped by hand
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'B' ends with its scope
void f_16() { CVec L; for (int &v : L) g = &v; } // W 'L' a local container's element
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope
int const *f_17() { CD L; auto &[v, a] = L; return &v; } // W 'L' returned
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope
void f_21() { for (int &v : g_Vec) g = &v; } // C the container isn't a local
void f_22(CVec &_v) { for (int &v : _v) g = &v; } // C a parameter's referent
void f_23() { auto &[v, a] = g_D; g = &v; } // C a global's members
void f_24() { static int B[4]; for (int &v : B) g = &v; } // C static storage
void f_25() { int B[4]; for (int &v : B) { int const *p = &v; (void)p; } } // C kept by a local
void f_26() { CD L; auto &[v, a] = L; g_D.m_V = v; } // C a number read
void f_27(CD *_p) { auto &[v, a] = *_p; g = &v; } // C what a pointer points to
void f_28(int CD::*_pm) { g = &(g_D.*_pm); } // C
// The reviewer's direct stores (fleet r1, r68v.cpp).
struct CFoo { int m_V; CFoo *m_pNext; int m_Arr[4]; };
void d04() { CFoo L{}; auto &[v, n, a] = L; g_k<void *> = &v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope
void d10() { CFoo L{}; int CFoo::*pm = &CFoo::m_V; g_k<void *> = &(L.*pm); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'L' ends with its scope
void d20() { int B[4]; for (int &v : B) g_k<void *> = &v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'B' ends with its scope
void d24() { int B[8]; auto &rB = B; g_k<void *> = rB; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'B' ends with its scope
// Right programs whose only view of a local is such a name.
#define KC [[clang::annotate("malterlib-keeps-copy-of-argument")]]
template <typename T> struct TVec { TVec(); ~TVec(); TVec(TVec const &); DMibReturnsPart() T *begin(); DMibReturnsPart() T *end(); DMibReturnsPart() T const *begin() const; DMibReturnsPart() T const *end() const; void f_Insert(KC T const &_v); DMibReturnsPart() T &operator [] (int _i); DMibOwnedPart T *m_p; };
struct CPair { CD m_A; int m_B; };
struct CView { int const *m_p = nullptr; };
extern TVec<int> g_Ints; extern int g_n;
struct CMem { int mp_n; int const *mp_p; int mp_A[4]; TVec<CD> mp_V;
	void h1() { int B[4]; for (int &v : B) mp_n = v; } // C a number into a member
	void h2() { int B[4]; for (int i = 0; auto &v : B) mp_A[i++] = v; } // C numbers
	void h3() { CPair P; auto &[a, b] = P; mp_V.f_Insert(a); } // C a copy is kept
	void h4() { for (int &v : mp_A) mp_p = &v; } // C a member's element
	void h5() { CPair P; auto &[a, b] = P; mp_p = &mp_n; b = 1; } // C something else is stored
	void h6() { CD L; auto &[v, a] = L; mp_p = &v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
};
void h7() { TVec<CD> L; for (auto &v : L) g_n += v.m_V; } // C
void h8() { TVec<CD> L; TVec<CD const *> K; for (auto &v : L) K.f_Insert(&v); } // C K ends first
void h9() { int B[4]; CView K; for (int &v : B) K.m_p = &v; } // C
void h10() { int B[4]; int const *p = nullptr; for (int &v : B) p = p ? p : &v; g_n = *p; } // C
void h11() { CPair P; auto &[a, b] = P; auto f = [&] { g_n = b; }; f(); } // C
int h12() { CPair P; auto &[a, b] = P; return b; } // C by value
CD h13() { CPair P; auto &[a, b] = P; return a; } // C by value
void h14(int (&o_A)[4]) { int B[4]; for (int i = 0; i < 4; ++i) { int &v = B[i]; o_A[i] = v; } } // C
void h15(int const *&o_p) { int B[4]; for (int &v : B) o_p = &v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'B' ends with its scope, but a view of it (its address, a re{{.*}}
void h16() { static CPair P; auto &[a, b] = P; g = &b; } // C static
void h17() { CPair P; auto &[a, b] = P; int const *&r = g; r = &g_n; g_n = b; } // C
void h18() { int const *A[2]; int B[2]; for (auto &p : A) for (int &v : B) p = &v; } // C a local array of pointers, before
