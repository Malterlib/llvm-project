// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -fblocks

// The order of the operands of every kind of expression, as C++17 and later fix it (DEFINITION 2.1.9a), in the flow that this check reads: `_a` has the
// write that spoils `p` in the operand written first, `_b` in the other. W: the write can run before the read, reported; C: it can't, clean.
// Of the built-in compound assignments also with a side that has blocks of its own.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using namespace NMib; using namespace NMib::NConcurrency;
namespace std { using size_t = decltype(sizeof(0)); template <typename T> struct initializer_list { T const *m_p; size_t m_n; T const *begin() const { return m_p; } T const *end() const { return m_p + m_n; } };
struct strong_ordering { int m_v; static strong_ordering const less, equal, greater; friend bool operator <(strong_ordering, int); friend bool operator ==(strong_ordering, int); }; inline constexpr strong_ordering strong_ordering::less{-1}; inline constexpr strong_ordering strong_ordering::equal{0}; inline constexpr strong_ordering strong_ordering::greater{1}; }
inline void *operator new(std::size_t, void *_p) noexcept { return _p; } inline void *operator new[](std::size_t, void *_p) noexcept { return _p; } void *operator new(std::size_t, int, int);
extern int g_a[4]; extern bool g_b; extern bool g_b2;
struct CC { int m_i; CC(); CC(int, int); CC(CC const &); CC &operator =(CC const &); CC &operator +=(CC const &); CC &operator <<(CC const &); int operator ,(CC const &); int operator &&(CC const &); int operator ||(CC const &); int &operator [](int); int &operator [](int, int); int operator ->*(int CC::*); int f_One(int); static int fs_One(int); int operator ()(int); int operator ()(int, int); CC operator +(CC const &) const; bool operator ==(CC const &) const; std::strong_ordering operator <=>(CC const &) const; };
CC &operator <<=(CC &, CC const &); CC &operator >>(CC &, CC const &); extern CC g_C; CC fg_C(int); CC &fg_CR(int); CC *fg_CP(int); int CC::*fg_M(int); int (CC::*fg_MF())(int);
struct CS { static int operator [](int); static int operator ()(int); }; CS &fg_SR(int);
struct CE { int f_One(this CE &, int); int f_Two(this CE &, int, int); template <typename T> int f_T(this T &&, int); int operator ()(this CE &, int); int operator [](this CE &, int); }; extern CE g_E; CE &fg_ER(int);
typedef int CTwo[2]; struct CAg { int m_a; int m_b; }; struct CL { CL(std::initializer_list<int>); };
int fg_Int(int); int &fg_IR(int); int *fg_PR(int); int *&fg_PPR(int); void *fg_V(int); typedef int (*FOne)(int); FOne fg_F(int); void fg_Two(int, int); template <typename... T> void fg_Pack(T...); void fg_Dots(int, ...); _Atomic(int) *fg_AR(int); typedef int CVec __attribute__((vector_size(8))); CVec fg_Vec(int);
template <typename T> void fg_Take(T &&) { } void fg_CPT(CC *); void fg_IPT(int *);
inline constexpr int gc_X = 1; int fg_NeedI(DMibStaticStorage int const *_p);
void assign_plain_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] = fg_NeedI(p)); } // C
void assign_plain_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] = (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void assign_both_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, (p = &L, g_a[1]))] = ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void assign_both_b() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, fg_NeedI(p))] = ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void assign_deref_plain_a() { int L = 0; int const *p = &gc_X; (void)(*fg_PR((p = &L, g_a[1])) = fg_NeedI(p)); } // C
void assign_deref_plain_b() { int L = 0; int const *p = &gc_X; (void)(*fg_PR(fg_NeedI(p)) = (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void assign_deref_both_a() { int L = 0; int const *p = &gc_X; (void)(*fg_PR((g_b ? 1 : 2, (p = &L, g_a[1]))) = ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void assign_deref_both_b() { int L = 0; int const *p = &gc_X; (void)(*fg_PR((g_b ? 1 : 2, fg_NeedI(p))) = ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void assign_braces_plain_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] = {fg_NeedI(p)}); } // C
void assign_braces_plain_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] = {(p = &L, g_a[1])}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void assign_braces_both_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, (p = &L, g_a[1]))] = {((void)(g_b && g_b2), fg_NeedI(p))}); } // C
void assign_braces_both_b() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, fg_NeedI(p))] = {((void)(g_b && g_b2), (p = &L, g_a[1]))}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_plain_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] += fg_NeedI(p)); } // C
void add_assign_plain_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_cond_a_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, (p = &L, g_a[1]))] += fg_NeedI(p)); } // C
void add_assign_cond_a_b() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, fg_NeedI(p))] += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_cond_b_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] += (g_b ? 1 : 2, fg_NeedI(p))); } // C
void add_assign_cond_b_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] += (g_b ? 1 : 2, (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_and_b_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] += ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void add_assign_and_b_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] += ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_stmt_a_a() { int L = 0; int const *p = &gc_X; (void)(g_a[({ (p = &L, g_a[1]); })] += fg_NeedI(p)); } // C
void add_assign_stmt_a_b() { int L = 0; int const *p = &gc_X; (void)(g_a[({ fg_NeedI(p); })] += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(g_a[([] { return 1; }(), (p = &L, g_a[1]))] += fg_NeedI(p)); } // C
void add_assign_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(g_a[([] { return 1; }(), fg_NeedI(p))] += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] += ([] { return 1; }(), fg_NeedI(p))); } // C
void add_assign_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] += ([] { return 1; }(), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_in_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(g_a[([&] { return (p = &L, g_a[1]); }())] += fg_NeedI(p)); } // C
void add_assign_in_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(g_a[([&] { return fg_NeedI(p); }())] += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_in_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] += ([&] { return fg_NeedI(p); }())); } // C
void add_assign_in_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] += ([&] { return (p = &L, g_a[1]); }())); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_both_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, (p = &L, g_a[1]))] += ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void add_assign_both_b() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, fg_NeedI(p))] += ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void sub_assign_plain_a() { int L = 0; int const *p = &gc_X; (void)(*fg_PR((p = &L, g_a[1])) -= fg_NeedI(p)); } // C
void sub_assign_plain_b() { int L = 0; int const *p = &gc_X; (void)(*fg_PR(fg_NeedI(p)) -= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void sub_assign_cond_a_a() { int L = 0; int const *p = &gc_X; (void)(*fg_PR((g_b ? 1 : 2, (p = &L, g_a[1]))) -= fg_NeedI(p)); } // C
void sub_assign_cond_a_b() { int L = 0; int const *p = &gc_X; (void)(*fg_PR((g_b ? 1 : 2, fg_NeedI(p))) -= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void sub_assign_cond_b_a() { int L = 0; int const *p = &gc_X; (void)(*fg_PR((p = &L, g_a[1])) -= (g_b ? 1 : 2, fg_NeedI(p))); } // C
void sub_assign_cond_b_b() { int L = 0; int const *p = &gc_X; (void)(*fg_PR(fg_NeedI(p)) -= (g_b ? 1 : 2, (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void sub_assign_and_b_a() { int L = 0; int const *p = &gc_X; (void)(*fg_PR((p = &L, g_a[1])) -= ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void sub_assign_and_b_b() { int L = 0; int const *p = &gc_X; (void)(*fg_PR(fg_NeedI(p)) -= ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void sub_assign_stmt_a_a() { int L = 0; int const *p = &gc_X; (void)(*fg_PR(({ (p = &L, g_a[1]); })) -= fg_NeedI(p)); } // C
void sub_assign_stmt_a_b() { int L = 0; int const *p = &gc_X; (void)(*fg_PR(({ fg_NeedI(p); })) -= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void sub_assign_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(*fg_PR(([] { return 1; }(), (p = &L, g_a[1]))) -= fg_NeedI(p)); } // C
void sub_assign_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(*fg_PR(([] { return 1; }(), fg_NeedI(p))) -= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void sub_assign_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(*fg_PR((p = &L, g_a[1])) -= ([] { return 1; }(), fg_NeedI(p))); } // C
void sub_assign_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(*fg_PR(fg_NeedI(p)) -= ([] { return 1; }(), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void sub_assign_in_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(*fg_PR(([&] { return (p = &L, g_a[1]); }())) -= fg_NeedI(p)); } // C
void sub_assign_in_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(*fg_PR(([&] { return fg_NeedI(p); }())) -= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void sub_assign_in_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(*fg_PR((p = &L, g_a[1])) -= ([&] { return fg_NeedI(p); }())); } // C
void sub_assign_in_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(*fg_PR(fg_NeedI(p)) -= ([&] { return (p = &L, g_a[1]); }())); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void sub_assign_both_a() { int L = 0; int const *p = &gc_X; (void)(*fg_PR((g_b ? 1 : 2, (p = &L, g_a[1]))) -= ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void sub_assign_both_b() { int L = 0; int const *p = &gc_X; (void)(*fg_PR((g_b ? 1 : 2, fg_NeedI(p))) -= ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shl_assign_plain_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] <<= fg_NeedI(p)); } // C
void shl_assign_plain_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] <<= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shl_assign_cond_a_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, (p = &L, g_a[1]))] <<= fg_NeedI(p)); } // C
void shl_assign_cond_a_b() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, fg_NeedI(p))] <<= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shl_assign_cond_b_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] <<= (g_b ? 1 : 2, fg_NeedI(p))); } // C
void shl_assign_cond_b_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] <<= (g_b ? 1 : 2, (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shl_assign_and_b_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] <<= ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void shl_assign_and_b_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] <<= ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shl_assign_stmt_a_a() { int L = 0; int const *p = &gc_X; (void)(g_a[({ (p = &L, g_a[1]); })] <<= fg_NeedI(p)); } // C
void shl_assign_stmt_a_b() { int L = 0; int const *p = &gc_X; (void)(g_a[({ fg_NeedI(p); })] <<= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shl_assign_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(g_a[([] { return 1; }(), (p = &L, g_a[1]))] <<= fg_NeedI(p)); } // C
void shl_assign_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(g_a[([] { return 1; }(), fg_NeedI(p))] <<= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shl_assign_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] <<= ([] { return 1; }(), fg_NeedI(p))); } // C
void shl_assign_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] <<= ([] { return 1; }(), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shl_assign_in_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(g_a[([&] { return (p = &L, g_a[1]); }())] <<= fg_NeedI(p)); } // C
void shl_assign_in_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(g_a[([&] { return fg_NeedI(p); }())] <<= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shl_assign_in_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] <<= ([&] { return fg_NeedI(p); }())); } // C
void shl_assign_in_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] <<= ([&] { return (p = &L, g_a[1]); }())); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shl_assign_both_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, (p = &L, g_a[1]))] <<= ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void shl_assign_both_b() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, fg_NeedI(p))] <<= ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void or_assign_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_IR((p = &L, g_a[1])) |= fg_NeedI(p)); } // C
void or_assign_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_IR(fg_NeedI(p)) |= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void or_assign_cond_a_a() { int L = 0; int const *p = &gc_X; (void)(fg_IR((g_b ? 1 : 2, (p = &L, g_a[1]))) |= fg_NeedI(p)); } // C
void or_assign_cond_a_b() { int L = 0; int const *p = &gc_X; (void)(fg_IR((g_b ? 1 : 2, fg_NeedI(p))) |= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void or_assign_cond_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_IR((p = &L, g_a[1])) |= (g_b ? 1 : 2, fg_NeedI(p))); } // C
void or_assign_cond_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_IR(fg_NeedI(p)) |= (g_b ? 1 : 2, (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void or_assign_and_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_IR((p = &L, g_a[1])) |= ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void or_assign_and_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_IR(fg_NeedI(p)) |= ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void or_assign_stmt_a_a() { int L = 0; int const *p = &gc_X; (void)(fg_IR(({ (p = &L, g_a[1]); })) |= fg_NeedI(p)); } // C
void or_assign_stmt_a_b() { int L = 0; int const *p = &gc_X; (void)(fg_IR(({ fg_NeedI(p); })) |= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void or_assign_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(fg_IR(([] { return 1; }(), (p = &L, g_a[1]))) |= fg_NeedI(p)); } // C
void or_assign_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(fg_IR(([] { return 1; }(), fg_NeedI(p))) |= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void or_assign_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_IR((p = &L, g_a[1])) |= ([] { return 1; }(), fg_NeedI(p))); } // C
void or_assign_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_IR(fg_NeedI(p)) |= ([] { return 1; }(), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void or_assign_in_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(fg_IR(([&] { return (p = &L, g_a[1]); }())) |= fg_NeedI(p)); } // C
void or_assign_in_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(fg_IR(([&] { return fg_NeedI(p); }())) |= (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void or_assign_in_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_IR((p = &L, g_a[1])) |= ([&] { return fg_NeedI(p); }())); } // C
void or_assign_in_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_IR(fg_NeedI(p)) |= ([&] { return (p = &L, g_a[1]); }())); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void or_assign_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_IR((g_b ? 1 : 2, (p = &L, g_a[1]))) |= ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void or_assign_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_IR((g_b ? 1 : 2, fg_NeedI(p))) |= ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void ptr_add_assign_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_PPR((p = &L, g_a[1])) += fg_NeedI(p)); } // C
void ptr_add_assign_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_PPR(fg_NeedI(p)) += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void ptr_add_assign_cond_a_a() { int L = 0; int const *p = &gc_X; (void)(fg_PPR((g_b ? 1 : 2, (p = &L, g_a[1]))) += fg_NeedI(p)); } // C
void ptr_add_assign_cond_a_b() { int L = 0; int const *p = &gc_X; (void)(fg_PPR((g_b ? 1 : 2, fg_NeedI(p))) += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void ptr_add_assign_cond_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_PPR((p = &L, g_a[1])) += (g_b ? 1 : 2, fg_NeedI(p))); } // C
void ptr_add_assign_cond_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_PPR(fg_NeedI(p)) += (g_b ? 1 : 2, (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void ptr_add_assign_and_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_PPR((p = &L, g_a[1])) += ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void ptr_add_assign_and_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_PPR(fg_NeedI(p)) += ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void ptr_add_assign_stmt_a_a() { int L = 0; int const *p = &gc_X; (void)(fg_PPR(({ (p = &L, g_a[1]); })) += fg_NeedI(p)); } // C
void ptr_add_assign_stmt_a_b() { int L = 0; int const *p = &gc_X; (void)(fg_PPR(({ fg_NeedI(p); })) += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void ptr_add_assign_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(fg_PPR(([] { return 1; }(), (p = &L, g_a[1]))) += fg_NeedI(p)); } // C
void ptr_add_assign_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(fg_PPR(([] { return 1; }(), fg_NeedI(p))) += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void ptr_add_assign_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_PPR((p = &L, g_a[1])) += ([] { return 1; }(), fg_NeedI(p))); } // C
void ptr_add_assign_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_PPR(fg_NeedI(p)) += ([] { return 1; }(), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void ptr_add_assign_in_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(fg_PPR(([&] { return (p = &L, g_a[1]); }())) += fg_NeedI(p)); } // C
void ptr_add_assign_in_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(fg_PPR(([&] { return fg_NeedI(p); }())) += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void ptr_add_assign_in_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_PPR((p = &L, g_a[1])) += ([&] { return fg_NeedI(p); }())); } // C
void ptr_add_assign_in_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_PPR(fg_NeedI(p)) += ([&] { return (p = &L, g_a[1]); }())); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void ptr_add_assign_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_PPR((g_b ? 1 : 2, (p = &L, g_a[1]))) += ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void ptr_add_assign_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_PPR((g_b ? 1 : 2, fg_NeedI(p))) += ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_nested_plain_a() { int L = 0; int const *p = &gc_X; (void)((g_a[(p = &L, g_a[1])] += 1) += fg_NeedI(p)); } // C
void add_assign_nested_plain_b() { int L = 0; int const *p = &gc_X; (void)((g_a[fg_NeedI(p)] += 1) += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_nested_cond_a_a() { int L = 0; int const *p = &gc_X; (void)((g_a[(g_b ? 1 : 2, (p = &L, g_a[1]))] += 1) += fg_NeedI(p)); } // C
void add_assign_nested_cond_a_b() { int L = 0; int const *p = &gc_X; (void)((g_a[(g_b ? 1 : 2, fg_NeedI(p))] += 1) += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_nested_cond_b_a() { int L = 0; int const *p = &gc_X; (void)((g_a[(p = &L, g_a[1])] += 1) += (g_b ? 1 : 2, fg_NeedI(p))); } // C
void add_assign_nested_cond_b_b() { int L = 0; int const *p = &gc_X; (void)((g_a[fg_NeedI(p)] += 1) += (g_b ? 1 : 2, (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_nested_and_b_a() { int L = 0; int const *p = &gc_X; (void)((g_a[(p = &L, g_a[1])] += 1) += ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void add_assign_nested_and_b_b() { int L = 0; int const *p = &gc_X; (void)((g_a[fg_NeedI(p)] += 1) += ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_nested_stmt_a_a() { int L = 0; int const *p = &gc_X; (void)((g_a[({ (p = &L, g_a[1]); })] += 1) += fg_NeedI(p)); } // C
void add_assign_nested_stmt_a_b() { int L = 0; int const *p = &gc_X; (void)((g_a[({ fg_NeedI(p); })] += 1) += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_nested_closure_a_a() { int L = 0; int const *p = &gc_X; (void)((g_a[([] { return 1; }(), (p = &L, g_a[1]))] += 1) += fg_NeedI(p)); } // C
void add_assign_nested_closure_a_b() { int L = 0; int const *p = &gc_X; (void)((g_a[([] { return 1; }(), fg_NeedI(p))] += 1) += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_nested_closure_b_a() { int L = 0; int const *p = &gc_X; (void)((g_a[(p = &L, g_a[1])] += 1) += ([] { return 1; }(), fg_NeedI(p))); } // C
void add_assign_nested_closure_b_b() { int L = 0; int const *p = &gc_X; (void)((g_a[fg_NeedI(p)] += 1) += ([] { return 1; }(), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_nested_in_closure_a_a() { int L = 0; int const *p = &gc_X; (void)((g_a[([&] { return (p = &L, g_a[1]); }())] += 1) += fg_NeedI(p)); } // C
void add_assign_nested_in_closure_a_b() { int L = 0; int const *p = &gc_X; (void)((g_a[([&] { return fg_NeedI(p); }())] += 1) += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_nested_in_closure_b_a() { int L = 0; int const *p = &gc_X; (void)((g_a[(p = &L, g_a[1])] += 1) += ([&] { return fg_NeedI(p); }())); } // C
void add_assign_nested_in_closure_b_b() { int L = 0; int const *p = &gc_X; (void)((g_a[fg_NeedI(p)] += 1) += ([&] { return (p = &L, g_a[1]); }())); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_nested_both_a() { int L = 0; int const *p = &gc_X; (void)((g_a[(g_b ? 1 : 2, (p = &L, g_a[1]))] += 1) += ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void add_assign_nested_both_b() { int L = 0; int const *p = &gc_X; (void)((g_a[(g_b ? 1 : 2, fg_NeedI(p))] += 1) += ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_right_plain_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] += g_a[0] += fg_NeedI(p)); } // C
void add_assign_right_plain_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] += g_a[0] += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_right_cond_a_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, (p = &L, g_a[1]))] += g_a[0] += fg_NeedI(p)); } // C
void add_assign_right_cond_a_b() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, fg_NeedI(p))] += g_a[0] += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_right_cond_b_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] += g_a[0] += (g_b ? 1 : 2, fg_NeedI(p))); } // C
void add_assign_right_cond_b_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] += g_a[0] += (g_b ? 1 : 2, (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_right_and_b_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] += g_a[0] += ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void add_assign_right_and_b_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] += g_a[0] += ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_right_stmt_a_a() { int L = 0; int const *p = &gc_X; (void)(g_a[({ (p = &L, g_a[1]); })] += g_a[0] += fg_NeedI(p)); } // C
void add_assign_right_stmt_a_b() { int L = 0; int const *p = &gc_X; (void)(g_a[({ fg_NeedI(p); })] += g_a[0] += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_right_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(g_a[([] { return 1; }(), (p = &L, g_a[1]))] += g_a[0] += fg_NeedI(p)); } // C
void add_assign_right_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(g_a[([] { return 1; }(), fg_NeedI(p))] += g_a[0] += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_right_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] += g_a[0] += ([] { return 1; }(), fg_NeedI(p))); } // C
void add_assign_right_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] += g_a[0] += ([] { return 1; }(), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_right_in_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(g_a[([&] { return (p = &L, g_a[1]); }())] += g_a[0] += fg_NeedI(p)); } // C
void add_assign_right_in_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(g_a[([&] { return fg_NeedI(p); }())] += g_a[0] += (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_right_in_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(p = &L, g_a[1])] += g_a[0] += ([&] { return fg_NeedI(p); }())); } // C
void add_assign_right_in_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(g_a[fg_NeedI(p)] += g_a[0] += ([&] { return (p = &L, g_a[1]); }())); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_right_both_a() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, (p = &L, g_a[1]))] += g_a[0] += ((void)(g_b && g_b2), fg_NeedI(p))); } // C
void add_assign_right_both_b() { int L = 0; int const *p = &gc_X; (void)(g_a[(g_b ? 1 : 2, fg_NeedI(p))] += g_a[0] += ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_value_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[(p = &L, g_a[1])] += fg_NeedI(p))); } // C
void add_assign_value_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[fg_NeedI(p)] += (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_value_cond_a_a() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[(g_b ? 1 : 2, (p = &L, g_a[1]))] += fg_NeedI(p))); } // C
void add_assign_value_cond_a_b() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[(g_b ? 1 : 2, fg_NeedI(p))] += (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_value_cond_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[(p = &L, g_a[1])] += (g_b ? 1 : 2, fg_NeedI(p)))); } // C
void add_assign_value_cond_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[fg_NeedI(p)] += (g_b ? 1 : 2, (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_value_and_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[(p = &L, g_a[1])] += ((void)(g_b && g_b2), fg_NeedI(p)))); } // C
void add_assign_value_and_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[fg_NeedI(p)] += ((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_value_stmt_a_a() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[({ (p = &L, g_a[1]); })] += fg_NeedI(p))); } // C
void add_assign_value_stmt_a_b() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[({ fg_NeedI(p); })] += (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_value_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[([] { return 1; }(), (p = &L, g_a[1]))] += fg_NeedI(p))); } // C
void add_assign_value_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[([] { return 1; }(), fg_NeedI(p))] += (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_value_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[(p = &L, g_a[1])] += ([] { return 1; }(), fg_NeedI(p)))); } // C
void add_assign_value_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[fg_NeedI(p)] += ([] { return 1; }(), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_value_in_closure_a_a() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[([&] { return (p = &L, g_a[1]); }())] += fg_NeedI(p))); } // C
void add_assign_value_in_closure_a_b() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[([&] { return fg_NeedI(p); }())] += (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_value_in_closure_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[(p = &L, g_a[1])] += ([&] { return fg_NeedI(p); }()))); } // C
void add_assign_value_in_closure_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[fg_NeedI(p)] += ([&] { return (p = &L, g_a[1]); }()))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_assign_value_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[(g_b ? 1 : 2, (p = &L, g_a[1]))] += ((void)(g_b && g_b2), fg_NeedI(p)))); } // C
void add_assign_value_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_Int(g_a[(g_b ? 1 : 2, fg_NeedI(p))] += ((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_assign_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])) = fg_C(fg_NeedI(p))); } // C
void op_assign_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)) = fg_C((p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_assign_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) = fg_C(((void)(g_b && g_b2), fg_NeedI(p)))); } // C
void op_assign_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))) = fg_C(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_assign_braces_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])) = {fg_NeedI(p), 0}); } // C
void op_assign_braces_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)) = {(p = &L, g_a[1]), 0}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_assign_braces_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) = {((void)(g_b && g_b2), fg_NeedI(p)), 0}); } // C
void op_assign_braces_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))) = {((void)(g_b && g_b2), (p = &L, g_a[1])), 0}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_add_assign_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])) += fg_C(fg_NeedI(p))); } // C
void op_add_assign_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)) += fg_C((p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_add_assign_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) += fg_C(((void)(g_b && g_b2), fg_NeedI(p)))); } // C
void op_add_assign_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))) += fg_C(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_shl_assign_free_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])) <<= fg_C(fg_NeedI(p))); } // C
void op_shl_assign_free_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)) <<= fg_C((p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_shl_assign_free_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) <<= fg_C(((void)(g_b && g_b2), fg_NeedI(p)))); } // C
void op_shl_assign_free_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))) <<= fg_C(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_assign_called_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])).operator =(fg_C(fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_assign_called_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)).operator =(fg_C((p = &L, g_a[1])))); } // C
void op_assign_called_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))).operator =(fg_C(((void)(g_b && g_b2), fg_NeedI(p))))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_assign_called_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))).operator =(fg_C(((void)(g_b && g_b2), (p = &L, g_a[1]))))); } // C
void op_add_assign_called_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])).operator +=(fg_C(fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_add_assign_called_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)).operator +=(fg_C((p = &L, g_a[1])))); } // C
void op_add_assign_called_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))).operator +=(fg_C(((void)(g_b && g_b2), fg_NeedI(p))))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:165: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_add_assign_called_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))).operator +=(fg_C(((void)(g_b && g_b2), (p = &L, g_a[1]))))); } // C
void op_free_called_plain_a() { int L = 0; int const *p = &gc_X; (void)(operator <<=(fg_CR((p = &L, g_a[1])), fg_C(fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_free_called_plain_b() { int L = 0; int const *p = &gc_X; (void)(operator <<=(fg_CR(fg_NeedI(p)), fg_C((p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_free_called_both_a() { int L = 0; int const *p = &gc_X; (void)(operator <<=(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))), fg_C(((void)(g_b && g_b2), fg_NeedI(p))))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:161: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_free_called_both_b() { int L = 0; int const *p = &gc_X; (void)(operator <<=(fg_CR((g_b ? 1 : 2, fg_NeedI(p))), fg_C(((void)(g_b && g_b2), (p = &L, g_a[1]))))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shift_plain_a() { int L = 0; int const *p = &gc_X; (void)((p = &L, g_a[1]) << fg_NeedI(p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shift_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_NeedI(p) << (p = &L, g_a[1])); } // C
void shift_both_a() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, (p = &L, g_a[1])) << ((void)(g_b && g_b2), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shift_both_b() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, fg_NeedI(p)) << ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // C
void shift_right_plain_a() { int L = 0; int const *p = &gc_X; (void)((p = &L, g_a[1]) >> fg_NeedI(p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shift_right_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_NeedI(p) >> (p = &L, g_a[1])); } // C
void shift_right_both_a() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, (p = &L, g_a[1])) >> ((void)(g_b && g_b2), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shift_right_both_b() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, fg_NeedI(p)) >> ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // C
void op_shift_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])) << fg_C(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_shift_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)) << fg_C((p = &L, g_a[1]))); } // C
void op_shift_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) << fg_C(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_shift_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))) << fg_C(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void op_shift_free_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])) >> fg_C(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_shift_free_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)) >> fg_C((p = &L, g_a[1]))); } // C
void op_shift_free_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) >> fg_C(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:149: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_shift_free_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))) >> fg_C(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void comma_plain_a() { int L = 0; int const *p = &gc_X; (void)((p = &L, g_a[1]), fg_NeedI(p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void comma_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_NeedI(p), (p = &L, g_a[1])); } // C
void comma_both_a() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void comma_both_b() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // C
void op_comma_plain_a() { int L = 0; int const *p = &gc_X; (void)((fg_CR((p = &L, g_a[1])) , fg_C(fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_comma_plain_b() { int L = 0; int const *p = &gc_X; (void)((fg_CR(fg_NeedI(p)) , fg_C((p = &L, g_a[1])))); } // C
void op_comma_both_a() { int L = 0; int const *p = &gc_X; (void)((fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) , fg_C(((void)(g_b && g_b2), fg_NeedI(p))))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_comma_both_b() { int L = 0; int const *p = &gc_X; (void)((fg_CR((g_b ? 1 : 2, fg_NeedI(p))) , fg_C(((void)(g_b && g_b2), (p = &L, g_a[1]))))); } // C
void and_plain_a() { int L = 0; int const *p = &gc_X; (void)((p = &L, g_a[1]) && fg_NeedI(p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void and_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_NeedI(p) && (p = &L, g_a[1])); } // C
void and_both_a() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, (p = &L, g_a[1])) && ((void)(g_b && g_b2), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void and_both_b() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, fg_NeedI(p)) && ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // C
void or_plain_a() { int L = 0; int const *p = &gc_X; (void)((p = &L, g_a[1]) || fg_NeedI(p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void or_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_NeedI(p) || (p = &L, g_a[1])); } // C
void or_both_a() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, (p = &L, g_a[1])) || ((void)(g_b && g_b2), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void or_both_b() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, fg_NeedI(p)) || ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // C
void op_and_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])) && fg_C(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_and_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)) && fg_C((p = &L, g_a[1]))); } // C
void op_and_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) && fg_C(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_and_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))) && fg_C(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void op_or_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])) || fg_C(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_or_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)) || fg_C((p = &L, g_a[1]))); } // C
void op_or_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) || fg_C(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_or_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))) || fg_C(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void conditional_plain_a() { int L = 0; int const *p = &gc_X; (void)((p = &L, g_a[1]) ? fg_NeedI(p) : 0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void conditional_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_NeedI(p) ? (p = &L, g_a[1]) : 0); } // C
void conditional_both_a() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, (p = &L, g_a[1])) ? ((void)(g_b && g_b2), fg_NeedI(p)) : 0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:134: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void conditional_both_b() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, fg_NeedI(p)) ? ((void)(g_b && g_b2), (p = &L, g_a[1])) : 0); } // C
void conditional_gnu_plain_a() { int L = 0; int const *p = &gc_X; (void)((p = &L, g_a[1]) ?: fg_NeedI(p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void conditional_gnu_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_NeedI(p) ?: (p = &L, g_a[1])); } // C
void conditional_gnu_both_a() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, (p = &L, g_a[1])) ?: ((void)(g_b && g_b2), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void conditional_gnu_both_b() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, fg_NeedI(p)) ?: ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // C
void subscript_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_PR((p = &L, g_a[1]))[fg_NeedI(p)]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void subscript_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_PR(fg_NeedI(p))[(p = &L, g_a[1])]); } // C
void subscript_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_PR((g_b ? 1 : 2, (p = &L, g_a[1])))[((void)(g_b && g_b2), fg_NeedI(p))]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void subscript_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_PR((g_b ? 1 : 2, fg_NeedI(p)))[((void)(g_b && g_b2), (p = &L, g_a[1]))]); } // C
void subscript_turned_plain_a() { int L = 0; int const *p = &gc_X; (void)(((p = &L, g_a[1]))[fg_PR(fg_NeedI(p))]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void subscript_turned_plain_b() { int L = 0; int const *p = &gc_X; (void)((fg_NeedI(p))[fg_PR((p = &L, g_a[1]))]); } // C
void subscript_turned_both_a() { int L = 0; int const *p = &gc_X; (void)(((g_b ? 1 : 2, (p = &L, g_a[1])))[fg_PR(((void)(g_b && g_b2), fg_NeedI(p)))]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:145: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void subscript_turned_both_b() { int L = 0; int const *p = &gc_X; (void)(((g_b ? 1 : 2, fg_NeedI(p)))[fg_PR(((void)(g_b && g_b2), (p = &L, g_a[1])))]); } // C
void op_subscript_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1]))[fg_NeedI(p)]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_subscript_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p))[(p = &L, g_a[1])]); } // C
void op_subscript_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1])))[((void)(g_b && g_b2), fg_NeedI(p))]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:140: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_subscript_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p)))[((void)(g_b && g_b2), (p = &L, g_a[1]))]); } // C
void op_subscript_two_plain_a() { int L = 0; int const *p = &gc_X; (void)(g_C[(p = &L, g_a[1]), fg_NeedI(p)]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_subscript_two_plain_b() { int L = 0; int const *p = &gc_X; (void)(g_C[fg_NeedI(p), (p = &L, g_a[1])]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_subscript_two_both_a() { int L = 0; int const *p = &gc_X; (void)(g_C[(g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p))]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_subscript_two_both_b() { int L = 0; int const *p = &gc_X; (void)(g_C[(g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1]))]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_subscript_static_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_SR((p = &L, g_a[1]))[fg_NeedI(p)]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_subscript_static_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_SR(fg_NeedI(p))[(p = &L, g_a[1])]); } // C
void op_subscript_static_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_SR((g_b ? 1 : 2, (p = &L, g_a[1])))[((void)(g_b && g_b2), fg_NeedI(p))]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_subscript_static_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_SR((g_b ? 1 : 2, fg_NeedI(p)))[((void)(g_b && g_b2), (p = &L, g_a[1]))]); } // C
void member_pointer_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])).*fg_M(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void member_pointer_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)).*fg_M((p = &L, g_a[1]))); } // C
void member_pointer_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))).*fg_M(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:148: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void member_pointer_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))).*fg_M(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void member_pointer_arrow_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CP((p = &L, g_a[1]))->*fg_M(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void member_pointer_arrow_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CP(fg_NeedI(p))->*fg_M((p = &L, g_a[1]))); } // C
void member_pointer_arrow_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CP((g_b ? 1 : 2, (p = &L, g_a[1])))->*fg_M(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:155: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void member_pointer_arrow_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CP((g_b ? 1 : 2, fg_NeedI(p)))->*fg_M(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void op_member_pointer_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1]))->*fg_M(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_member_pointer_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p))->*fg_M((p = &L, g_a[1]))); } // C
void op_member_pointer_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1])))->*fg_M(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_member_pointer_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p)))->*fg_M(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void callee_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_F((p = &L, g_a[1]))(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void callee_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_F(fg_NeedI(p))((p = &L, g_a[1]))); } // C
void callee_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_F((g_b ? 1 : 2, (p = &L, g_a[1])))(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:133: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void callee_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_F((g_b ? 1 : 2, fg_NeedI(p)))(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void arguments_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_Two((p = &L, g_a[1]), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void arguments_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_Two(fg_NeedI(p), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void arguments_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_Two((g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:138: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void arguments_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_Two((g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void arguments_pack_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_Pack((p = &L, g_a[1]), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void arguments_pack_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_Pack(fg_NeedI(p), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void arguments_pack_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_Pack((g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void arguments_pack_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_Pack((g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void arguments_ellipsis_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_Dots(0, (p = &L, g_a[1]), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void arguments_ellipsis_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_Dots(0, fg_NeedI(p), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void arguments_ellipsis_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_Dots(0, (g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:151: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void arguments_ellipsis_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_Dots(0, (g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void object_argument_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])).f_One(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void object_argument_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)).f_One((p = &L, g_a[1]))); } // C
void object_argument_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))).f_One(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:149: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void object_argument_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))).f_One(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void object_argument_arrow_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CP((p = &L, g_a[1]))->f_One(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void object_argument_arrow_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CP(fg_NeedI(p))->f_One((p = &L, g_a[1]))); } // C
void object_argument_arrow_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CP((g_b ? 1 : 2, (p = &L, g_a[1])))->f_One(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void object_argument_arrow_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CP((g_b ? 1 : 2, fg_NeedI(p)))->f_One(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void object_argument_static_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])).fs_One(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void object_argument_static_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)).fs_One((p = &L, g_a[1]))); } // C
void object_argument_static_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))).fs_One(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void object_argument_static_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))).fs_One(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void explicit_object_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_ER((p = &L, g_a[1])).f_One(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void explicit_object_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_ER(fg_NeedI(p)).f_One((p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void explicit_object_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_ER((g_b ? 1 : 2, (p = &L, g_a[1]))).f_One(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:149: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void explicit_object_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_ER((g_b ? 1 : 2, fg_NeedI(p))).f_One(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void explicit_object_arguments_plain_a() { int L = 0; int const *p = &gc_X; (void)(g_E.f_Two((p = &L, g_a[1]), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void explicit_object_arguments_plain_b() { int L = 0; int const *p = &gc_X; (void)(g_E.f_Two(fg_NeedI(p), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void explicit_object_arguments_both_a() { int L = 0; int const *p = &gc_X; (void)(g_E.f_Two((g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void explicit_object_arguments_both_b() { int L = 0; int const *p = &gc_X; (void)(g_E.f_Two((g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void explicit_object_template_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_ER((p = &L, g_a[1])).f_T(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void explicit_object_template_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_ER(fg_NeedI(p)).f_T((p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void explicit_object_template_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_ER((g_b ? 1 : 2, (p = &L, g_a[1]))).f_T(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void explicit_object_template_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_ER((g_b ? 1 : 2, fg_NeedI(p))).f_T(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void member_pointer_call_plain_a() { int L = 0; int const *p = &gc_X; (void)((fg_CR((p = &L, g_a[1])).*fg_MF())(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void member_pointer_call_plain_b() { int L = 0; int const *p = &gc_X; (void)((fg_CR(fg_NeedI(p)).*fg_MF())((p = &L, g_a[1]))); } // C
void member_pointer_call_both_a() { int L = 0; int const *p = &gc_X; (void)((fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))).*fg_MF())(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:158: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void member_pointer_call_both_b() { int L = 0; int const *p = &gc_X; (void)((fg_CR((g_b ? 1 : 2, fg_NeedI(p))).*fg_MF())(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void op_call_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1]))(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_call_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p))((p = &L, g_a[1]))); } // C
void op_call_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1])))(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_call_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p)))(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void op_call_arguments_plain_a() { int L = 0; int const *p = &gc_X; (void)(g_C((p = &L, g_a[1]), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_call_arguments_plain_b() { int L = 0; int const *p = &gc_X; (void)(g_C(fg_NeedI(p), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_call_arguments_both_a() { int L = 0; int const *p = &gc_X; (void)(g_C((g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_call_arguments_both_b() { int L = 0; int const *p = &gc_X; (void)(g_C((g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_call_static_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_SR((p = &L, g_a[1]))(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_call_static_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_SR(fg_NeedI(p))((p = &L, g_a[1]))); } // C
void op_call_static_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_SR((g_b ? 1 : 2, (p = &L, g_a[1])))(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_call_static_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_SR((g_b ? 1 : 2, fg_NeedI(p)))(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void op_call_explicit_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_ER((p = &L, g_a[1]))(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_call_explicit_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_ER(fg_NeedI(p))((p = &L, g_a[1]))); } // C
void op_call_explicit_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_ER((g_b ? 1 : 2, (p = &L, g_a[1])))(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_call_explicit_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_ER((g_b ? 1 : 2, fg_NeedI(p)))(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void op_subscript_explicit_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_ER((p = &L, g_a[1]))[fg_NeedI(p)]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_subscript_explicit_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_ER(fg_NeedI(p))[(p = &L, g_a[1])]); } // C
void op_subscript_explicit_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_ER((g_b ? 1 : 2, (p = &L, g_a[1])))[((void)(g_b && g_b2), fg_NeedI(p))]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:149: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_subscript_explicit_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_ER((g_b ? 1 : 2, fg_NeedI(p)))[((void)(g_b && g_b2), (p = &L, g_a[1]))]); } // C
void construct_plain_a() { int L = 0; int const *p = &gc_X; (void)(CC((p = &L, g_a[1]), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void construct_plain_b() { int L = 0; int const *p = &gc_X; (void)(CC(fg_NeedI(p), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void construct_both_a() { int L = 0; int const *p = &gc_X; (void)(CC((g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:134: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void construct_both_b() { int L = 0; int const *p = &gc_X; (void)(CC((g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void construct_braces_plain_a() { int L = 0; int const *p = &gc_X; (void)(CC{(p = &L, g_a[1]), fg_NeedI(p)}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void construct_braces_plain_b() { int L = 0; int const *p = &gc_X; (void)(CC{fg_NeedI(p), (p = &L, g_a[1])}); } // C
void construct_braces_both_a() { int L = 0; int const *p = &gc_X; (void)(CC{(g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p))}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void construct_braces_both_b() { int L = 0; int const *p = &gc_X; (void)(CC{(g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1]))}); } // C
void construct_list_plain_a() { int L = 0; int const *p = &gc_X; (void)(CL{(p = &L, g_a[1]), fg_NeedI(p)}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void construct_list_plain_b() { int L = 0; int const *p = &gc_X; (void)(CL{fg_NeedI(p), (p = &L, g_a[1])}); } // C
void construct_list_both_a() { int L = 0; int const *p = &gc_X; (void)(CL{(g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p))}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void construct_list_both_b() { int L = 0; int const *p = &gc_X; (void)(CL{(g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1]))}); } // C
void aggregate_braces_plain_a() { int L = 0; int const *p = &gc_X; (void)(CAg{(p = &L, g_a[1]), fg_NeedI(p)}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void aggregate_braces_plain_b() { int L = 0; int const *p = &gc_X; (void)(CAg{fg_NeedI(p), (p = &L, g_a[1])}); } // C
void aggregate_braces_both_a() { int L = 0; int const *p = &gc_X; (void)(CAg{(g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p))}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void aggregate_braces_both_b() { int L = 0; int const *p = &gc_X; (void)(CAg{(g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1]))}); } // C
void aggregate_parens_plain_a() { int L = 0; int const *p = &gc_X; (void)(CAg((p = &L, g_a[1]), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void aggregate_parens_plain_b() { int L = 0; int const *p = &gc_X; (void)(CAg(fg_NeedI(p), (p = &L, g_a[1]))); } // C
void aggregate_parens_both_a() { int L = 0; int const *p = &gc_X; (void)(CAg((g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void aggregate_parens_both_b() { int L = 0; int const *p = &gc_X; (void)(CAg((g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1])))); } // C
void array_braces_plain_a() { int L = 0; int const *p = &gc_X; (void)(CTwo{(p = &L, g_a[1]), fg_NeedI(p)}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void array_braces_plain_b() { int L = 0; int const *p = &gc_X; (void)(CTwo{fg_NeedI(p), (p = &L, g_a[1])}); } // C
void array_braces_both_a() { int L = 0; int const *p = &gc_X; (void)(CTwo{(g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p))}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void array_braces_both_b() { int L = 0; int const *p = &gc_X; (void)(CTwo{(g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1]))}); } // C
void new_arguments_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CPT(new CC((p = &L, g_a[1]), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_arguments_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CPT(new CC(fg_NeedI(p), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_arguments_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CPT(new CC((g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p))))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:149: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_arguments_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CPT(new CC((g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1]))))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_place_init_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CPT(new (fg_V((p = &L, g_a[1]))) CC(fg_NeedI(p), 0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_place_init_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CPT(new (fg_V(fg_NeedI(p))) CC((p = &L, g_a[1]), 0))); } // C
void new_place_init_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CPT(new (fg_V((g_b ? 1 : 2, (p = &L, g_a[1])))) CC(((void)(g_b && g_b2), fg_NeedI(p)), 0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_place_init_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CPT(new (fg_V((g_b ? 1 : 2, fg_NeedI(p)))) CC(((void)(g_b && g_b2), (p = &L, g_a[1])), 0))); } // C
void new_place_init_number_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new (fg_V((p = &L, g_a[1]))) int(fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_place_init_number_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new (fg_V(fg_NeedI(p))) int((p = &L, g_a[1])))); } // C
void new_place_init_number_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new (fg_V((g_b ? 1 : 2, (p = &L, g_a[1])))) int(((void)(g_b && g_b2), fg_NeedI(p))))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:165: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_place_init_number_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new (fg_V((g_b ? 1 : 2, fg_NeedI(p)))) int(((void)(g_b && g_b2), (p = &L, g_a[1]))))); } // C
void new_place_two_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new ((p = &L, g_a[1]), fg_NeedI(p)) int(0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_place_two_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new (fg_NeedI(p), (p = &L, g_a[1])) int(0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_place_two_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new ((g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p))) int(0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_place_two_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new ((g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1]))) int(0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_size_init_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new int[(p = &L, g_a[1])]{fg_NeedI(p)})); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_size_init_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new int[fg_NeedI(p)]{(p = &L, g_a[1])})); } // C
void new_size_init_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new int[(g_b ? 1 : 2, (p = &L, g_a[1]))]{((void)(g_b && g_b2), fg_NeedI(p))})); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_size_init_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new int[(g_b ? 1 : 2, fg_NeedI(p))]{((void)(g_b && g_b2), (p = &L, g_a[1]))})); } // C
void new_place_size_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new (fg_V((p = &L, g_a[1]))) int[fg_NeedI(p)])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_place_size_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new (fg_V(fg_NeedI(p))) int[(p = &L, g_a[1])])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_place_size_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new (fg_V((g_b ? 1 : 2, (p = &L, g_a[1])))) int[((void)(g_b && g_b2), fg_NeedI(p))])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:158: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void new_place_size_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_IPT(new (fg_V((g_b ? 1 : 2, fg_NeedI(p)))) int[((void)(g_b && g_b2), (p = &L, g_a[1]))])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_plain_a() { int L = 0; int const *p = &gc_X; (void)((p = &L, g_a[1]) + fg_NeedI(p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_NeedI(p) + (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_both_a() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, (p = &L, g_a[1])) + ((void)(g_b && g_b2), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void add_both_b() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, fg_NeedI(p)) + ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void less_plain_a() { int L = 0; int const *p = &gc_X; (void)((p = &L, g_a[1]) < fg_NeedI(p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void less_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_NeedI(p) < (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void less_both_a() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, (p = &L, g_a[1])) < ((void)(g_b && g_b2), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void less_both_b() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, fg_NeedI(p)) < ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void equal_plain_a() { int L = 0; int const *p = &gc_X; (void)((p = &L, g_a[1]) == fg_NeedI(p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void equal_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_NeedI(p) == (p = &L, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void equal_both_a() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, (p = &L, g_a[1])) == ((void)(g_b && g_b2), fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void equal_both_b() { int L = 0; int const *p = &gc_X; (void)((g_b ? 1 : 2, fg_NeedI(p)) == ((void)(g_b && g_b2), (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void spaceship_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_Take((p = &L, g_a[1]) <=> fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void spaceship_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_Take(fg_NeedI(p) <=> (p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void spaceship_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_Take((g_b ? 1 : 2, (p = &L, g_a[1])) <=> ((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void spaceship_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_Take((g_b ? 1 : 2, fg_NeedI(p)) <=> ((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_add_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])) + fg_C(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_add_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)) + fg_C((p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_add_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) + fg_C(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_add_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))) + fg_C(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_equal_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])) == fg_C(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_equal_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)) == fg_C((p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_equal_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) == fg_C(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_equal_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))) == fg_C(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_not_equal_rewritten_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])) != fg_C(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_not_equal_rewritten_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)) != fg_C((p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_not_equal_rewritten_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) != fg_C(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:158: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_not_equal_rewritten_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))) != fg_C(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_less_rewritten_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((p = &L, g_a[1])) < fg_C(fg_NeedI(p))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_less_rewritten_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR(fg_NeedI(p)) < fg_C((p = &L, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_less_rewritten_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, (p = &L, g_a[1]))) < fg_C(((void)(g_b && g_b2), fg_NeedI(p)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void op_less_rewritten_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_CR((g_b ? 1 : 2, fg_NeedI(p))) < fg_C(((void)(g_b && g_b2), (p = &L, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void captures_plain_a() { int L = 0; int const *p = &gc_X; (void)(fg_Take([x = (p = &L, g_a[1]), y = fg_NeedI(p)] { return x + y; })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void captures_plain_b() { int L = 0; int const *p = &gc_X; (void)(fg_Take([x = fg_NeedI(p), y = (p = &L, g_a[1])] { return x + y; })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void captures_cond_b_a() { int L = 0; int const *p = &gc_X; (void)(fg_Take([x = (p = &L, g_a[1]), y = (g_b ? 1 : 2, fg_NeedI(p))] { return x + y; })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void captures_cond_b_b() { int L = 0; int const *p = &gc_X; (void)(fg_Take([x = fg_NeedI(p), y = (g_b ? 1 : 2, (p = &L, g_a[1]))] { return x + y; })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void captures_both_a() { int L = 0; int const *p = &gc_X; (void)(fg_Take([x = (g_b ? 1 : 2, (p = &L, g_a[1])), y = ((void)(g_b && g_b2), fg_NeedI(p))] { return x + y; })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void captures_both_b() { int L = 0; int const *p = &gc_X; (void)(fg_Take([x = (g_b ? 1 : 2, fg_NeedI(p)), y = ((void)(g_b && g_b2), (p = &L, g_a[1]))] { return x + y; })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void atomic_plain_a() { int L = 0; int const *p = &gc_X; (void)(__atomic_fetch_add(fg_PR((p = &L, g_a[1])), fg_NeedI(p), 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void atomic_plain_b() { int L = 0; int const *p = &gc_X; (void)(__atomic_fetch_add(fg_PR(fg_NeedI(p)), (p = &L, g_a[1]), 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void atomic_both_a() { int L = 0; int const *p = &gc_X; (void)(__atomic_fetch_add(fg_PR((g_b ? 1 : 2, (p = &L, g_a[1]))), ((void)(g_b && g_b2), fg_NeedI(p)), 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void atomic_both_b() { int L = 0; int const *p = &gc_X; (void)(__atomic_fetch_add(fg_PR((g_b ? 1 : 2, fg_NeedI(p))), ((void)(g_b && g_b2), (p = &L, g_a[1])), 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void atomic_c11_plain_a() { int L = 0; int const *p = &gc_X; (void)(__c11_atomic_fetch_add(fg_AR((p = &L, g_a[1])), fg_NeedI(p), 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void atomic_c11_plain_b() { int L = 0; int const *p = &gc_X; (void)(__c11_atomic_fetch_add(fg_AR(fg_NeedI(p)), (p = &L, g_a[1]), 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void atomic_c11_both_a() { int L = 0; int const *p = &gc_X; (void)(__c11_atomic_fetch_add(fg_AR((g_b ? 1 : 2, (p = &L, g_a[1]))), ((void)(g_b && g_b2), fg_NeedI(p)), 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void atomic_c11_both_b() { int L = 0; int const *p = &gc_X; (void)(__c11_atomic_fetch_add(fg_AR((g_b ? 1 : 2, fg_NeedI(p))), ((void)(g_b && g_b2), (p = &L, g_a[1])), 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void builtin_plain_a() { int L = 0; int const *p = &gc_X; (void)(__builtin_add_overflow((p = &L, g_a[1]), fg_NeedI(p), &g_a[0])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void builtin_plain_b() { int L = 0; int const *p = &gc_X; (void)(__builtin_add_overflow(fg_NeedI(p), (p = &L, g_a[1]), &g_a[0])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void builtin_both_a() { int L = 0; int const *p = &gc_X; (void)(__builtin_add_overflow((g_b ? 1 : 2, (p = &L, g_a[1])), ((void)(g_b && g_b2), fg_NeedI(p)), &g_a[0])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:152: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void builtin_both_b() { int L = 0; int const *p = &gc_X; (void)(__builtin_add_overflow((g_b ? 1 : 2, fg_NeedI(p)), ((void)(g_b && g_b2), (p = &L, g_a[1])), &g_a[0])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shuffle_plain_a() { int L = 0; int const *p = &gc_X; (void)(__builtin_shufflevector(fg_Vec((p = &L, g_a[1])), fg_Vec(fg_NeedI(p)), 0, 1)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shuffle_plain_b() { int L = 0; int const *p = &gc_X; (void)(__builtin_shufflevector(fg_Vec(fg_NeedI(p)), fg_Vec((p = &L, g_a[1])), 0, 1)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shuffle_both_a() { int L = 0; int const *p = &gc_X; (void)(__builtin_shufflevector(fg_Vec((g_b ? 1 : 2, (p = &L, g_a[1]))), fg_Vec(((void)(g_b && g_b2), fg_NeedI(p))), 0, 1)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:168: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void shuffle_both_b() { int L = 0; int const *p = &gc_X; (void)(__builtin_shufflevector(fg_Vec((g_b ? 1 : 2, fg_NeedI(p))), fg_Vec(((void)(g_b && g_b2), (p = &L, g_a[1]))), 0, 1)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
// What a closure is made with has no order, but each capture makes a member of its own, which no other names.
struct COwn { DMibStaticStorage int const *mp_p = nullptr; int const *mp_q = nullptr;
	void f_Captures(int _n) { int const *pStatic = &gc_X; [this, pStatic] { mp_p = pStatic; }(); [this, pStatic, _n] { mp_p = pStatic + _n * 0; }(); [this, p = &gc_X] { mp_p = p; }(); } // C
};
// After the expression: what is left in `p` by each order. What ends where the other operand throws doesn't read `p`.
void fg_NeedC(DMibStaticStorage char const *_p); struct CEnds { int m_i; CEnds(int); ~CEnds(); };
void after_capture_c() { char const *p = "abc"; auto l = [c = *p++, n = fg_Int(1)] { return c + n; }; l(); fg_NeedC(p); } // C stepped once in every order
void after_capture_loop_c() { char const *p = "abc"; while (*p) { auto l = [c = *p++, o = CEnds(1)] { return c; }; l(); } fg_NeedC(p); } // C
void after_atomic_c() { char const *p = "abc"; __atomic_fetch_add(&g_a[fg_Int(1)], *p++, 0); fg_NeedC(p); } // C
void after_size_c() { char const *p = "abc"; fg_IPT(new (fg_V(1)) int[*p++]); fg_NeedC(p); } // C
void after_sum_c() { char const *p = "abc"; int n = fg_Int(1) + *p++; fg_Take(n); fg_NeedC(p); } // C
void after_arguments_c() { char const *p = "abc"; fg_Two(fg_Int(1), *p++); fg_NeedC(p); } // C
void after_mended_c() { int L = 0; int const *p = &L; fg_Two(fg_Int(1), (p = &gc_X, 1)); fg_NeedI(p); } // C written in one operand only
void after_captures_read_too() { char const *p = "abc"; auto l = [c = *p++, d = *p] { return c + d; }; l(); fg_NeedC(p); } // W named (R478): `p` ends the same in every order, but `d` depends on it
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void after_captures_w() { int L = 0; int const *p = &gc_X; auto l = [a = (p = &L, fg_Int(1)), b = (p = &gc_X, fg_Int(2))] { return a + b; }; l(); fg_NeedI(p); } // W the first can be the last to run
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void after_captures_read_w() { char L[2] = {}; char const *p = L; auto l = [c = (p = "abc", fg_Int(1)), q = p] { return c + *q; }; l(); [q = p, n = (p = L, fg_Int(1))] { fg_NeedC(q); return n; }(); } // W the capture reads before or after
// CHECK-MESSAGES: :[[@LINE-1]]:180: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void after_atomic_w() { int L = 0; int const *p = &gc_X; __atomic_fetch_add(&g_a[(p = &L, fg_Int(1))], (p = &gc_X, fg_Int(2)), 0); fg_NeedI(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void after_size_w() { int L = 0; int const *p = &gc_X; fg_IPT(new (fg_V((p = &L, 1))) int[(p = &gc_X, fg_Int(2))]); fg_NeedI(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void after_sum_w() { int L = 0; int const *p = &gc_X; int n = (p = &L, fg_Int(1)) + (p = &gc_X, fg_Int(2)); fg_Take(n); fg_NeedI(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void after_arguments_w() { int L = 0; int const *p = &gc_X; fg_Two((p = &L, fg_Int(1)), (p = &gc_X, fg_Int(2))); fg_NeedI(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void after_handler_w() { int L = 0; int const *p = &gc_X; try { fg_Two(fg_Int(1), (p = &L, 1)); p = &gc_X; } catch (...) { fg_NeedI(p); } } // W the write, then the call throws
// CHECK-MESSAGES: :[[@LINE-1]]:133: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
void after_handler_capture_w() { int L = 0; int const *p = &gc_X; try { auto l = [n = fg_Int(1), b = (p = &L, 1)] { return n + b; }; l(); p = &gc_X; } catch (...) { fg_NeedI(p); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:175: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable 
