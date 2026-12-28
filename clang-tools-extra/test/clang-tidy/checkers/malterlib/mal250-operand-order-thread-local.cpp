// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -fblocks

// The order of operands (DEFINITION 2.1.9a): the right side of a compound assignment runs before the left, as of a simple one; an object before the
// arguments, but an explicit one in no order with them: clang runs it after them for Windows targets. `_a` has the address of the thread_local variable given to `p` in the operand written first, `_b` in the other. W: reported, C: clean.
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
thread_local int t_Value; extern int *g_pStored;
void assign_plain_a() { int *p = nullptr; (void)(g_a[(p = &t_Value, g_a[1])] = (g_pStored = p, 0)); } // C
void assign_plain_b() { int *p = nullptr; (void)(g_a[(g_pStored = p, 0)] = (p = &t_Value, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void assign_cond_b_a() { int *p = nullptr; (void)(g_a[(p = &t_Value, g_a[1])] = (g_b ? 1 : 2, (g_pStored = p, 0))); } // C
void assign_cond_b_b() { int *p = nullptr; (void)(g_a[(g_pStored = p, 0)] = (g_b ? 1 : 2, (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_plain_a() { int *p = nullptr; (void)(g_a[(p = &t_Value, g_a[1])] += (g_pStored = p, 0)); } // C
void add_assign_plain_b() { int *p = nullptr; (void)(g_a[(g_pStored = p, 0)] += (p = &t_Value, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_cond_a_a() { int *p = nullptr; (void)(g_a[(g_b ? 1 : 2, (p = &t_Value, g_a[1]))] += (g_pStored = p, 0)); } // C
void add_assign_cond_a_b() { int *p = nullptr; (void)(g_a[(g_b ? 1 : 2, (g_pStored = p, 0))] += (p = &t_Value, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_cond_b_a() { int *p = nullptr; (void)(g_a[(p = &t_Value, g_a[1])] += (g_b ? 1 : 2, (g_pStored = p, 0))); } // C
void add_assign_cond_b_b() { int *p = nullptr; (void)(g_a[(g_pStored = p, 0)] += (g_b ? 1 : 2, (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_and_b_a() { int *p = nullptr; (void)(g_a[(p = &t_Value, g_a[1])] += ((void)(g_b && g_b2), (g_pStored = p, 0))); } // C
void add_assign_and_b_b() { int *p = nullptr; (void)(g_a[(g_pStored = p, 0)] += ((void)(g_b && g_b2), (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_stmt_a_a() { int *p = nullptr; (void)(g_a[({ (p = &t_Value, g_a[1]); })] += (g_pStored = p, 0)); } // C
void add_assign_stmt_a_b() { int *p = nullptr; (void)(g_a[({ (g_pStored = p, 0); })] += (p = &t_Value, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_closure_a_a() { int *p = nullptr; (void)(g_a[([] { return 1; }(), (p = &t_Value, g_a[1]))] += (g_pStored = p, 0)); } // C
void add_assign_closure_a_b() { int *p = nullptr; (void)(g_a[([] { return 1; }(), (g_pStored = p, 0))] += (p = &t_Value, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_closure_b_a() { int *p = nullptr; (void)(g_a[(p = &t_Value, g_a[1])] += ([] { return 1; }(), (g_pStored = p, 0))); } // C
void add_assign_closure_b_b() { int *p = nullptr; (void)(g_a[(g_pStored = p, 0)] += ([] { return 1; }(), (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_both_a() { int *p = nullptr; (void)(g_a[(g_b ? 1 : 2, (p = &t_Value, g_a[1]))] += ((void)(g_b && g_b2), (g_pStored = p, 0))); } // C
void add_assign_both_b() { int *p = nullptr; (void)(g_a[(g_b ? 1 : 2, (g_pStored = p, 0))] += ((void)(g_b && g_b2), (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void sub_assign_plain_a() { int *p = nullptr; (void)(*fg_PR((p = &t_Value, g_a[1])) -= (g_pStored = p, 0)); } // C
void sub_assign_plain_b() { int *p = nullptr; (void)(*fg_PR((g_pStored = p, 0)) -= (p = &t_Value, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void sub_assign_cond_b_a() { int *p = nullptr; (void)(*fg_PR((p = &t_Value, g_a[1])) -= (g_b ? 1 : 2, (g_pStored = p, 0))); } // C
void sub_assign_cond_b_b() { int *p = nullptr; (void)(*fg_PR((g_pStored = p, 0)) -= (g_b ? 1 : 2, (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void shl_assign_plain_a() { int *p = nullptr; (void)(g_a[(p = &t_Value, g_a[1])] <<= (g_pStored = p, 0)); } // C
void shl_assign_plain_b() { int *p = nullptr; (void)(g_a[(g_pStored = p, 0)] <<= (p = &t_Value, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void shl_assign_cond_b_a() { int *p = nullptr; (void)(g_a[(p = &t_Value, g_a[1])] <<= (g_b ? 1 : 2, (g_pStored = p, 0))); } // C
void shl_assign_cond_b_b() { int *p = nullptr; (void)(g_a[(g_pStored = p, 0)] <<= (g_b ? 1 : 2, (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void or_assign_plain_a() { int *p = nullptr; (void)(fg_IR((p = &t_Value, g_a[1])) |= (g_pStored = p, 0)); } // C
void or_assign_plain_b() { int *p = nullptr; (void)(fg_IR((g_pStored = p, 0)) |= (p = &t_Value, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void or_assign_cond_b_a() { int *p = nullptr; (void)(fg_IR((p = &t_Value, g_a[1])) |= (g_b ? 1 : 2, (g_pStored = p, 0))); } // C
void or_assign_cond_b_b() { int *p = nullptr; (void)(fg_IR((g_pStored = p, 0)) |= (g_b ? 1 : 2, (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void ptr_add_assign_plain_a() { int *p = nullptr; (void)(fg_PPR((p = &t_Value, g_a[1])) += (g_pStored = p, 0)); } // C
void ptr_add_assign_plain_b() { int *p = nullptr; (void)(fg_PPR((g_pStored = p, 0)) += (p = &t_Value, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void ptr_add_assign_cond_b_a() { int *p = nullptr; (void)(fg_PPR((p = &t_Value, g_a[1])) += (g_b ? 1 : 2, (g_pStored = p, 0))); } // C
void ptr_add_assign_cond_b_b() { int *p = nullptr; (void)(fg_PPR((g_pStored = p, 0)) += (g_b ? 1 : 2, (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_nested_plain_a() { int *p = nullptr; (void)((g_a[(p = &t_Value, g_a[1])] += 1) += (g_pStored = p, 0)); } // C
void add_assign_nested_plain_b() { int *p = nullptr; (void)((g_a[(g_pStored = p, 0)] += 1) += (p = &t_Value, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_nested_cond_b_a() { int *p = nullptr; (void)((g_a[(p = &t_Value, g_a[1])] += 1) += (g_b ? 1 : 2, (g_pStored = p, 0))); } // C
void add_assign_nested_cond_b_b() { int *p = nullptr; (void)((g_a[(g_pStored = p, 0)] += 1) += (g_b ? 1 : 2, (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_right_plain_a() { int *p = nullptr; (void)(g_a[(p = &t_Value, g_a[1])] += g_a[0] += (g_pStored = p, 0)); } // C
void add_assign_right_plain_b() { int *p = nullptr; (void)(g_a[(g_pStored = p, 0)] += g_a[0] += (p = &t_Value, g_a[1])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_right_cond_b_a() { int *p = nullptr; (void)(g_a[(p = &t_Value, g_a[1])] += g_a[0] += (g_b ? 1 : 2, (g_pStored = p, 0))); } // C
void add_assign_right_cond_b_b() { int *p = nullptr; (void)(g_a[(g_pStored = p, 0)] += g_a[0] += (g_b ? 1 : 2, (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_value_plain_a() { int *p = nullptr; (void)(fg_Int(g_a[(p = &t_Value, g_a[1])] += (g_pStored = p, 0))); } // C
void add_assign_value_plain_b() { int *p = nullptr; (void)(fg_Int(g_a[(g_pStored = p, 0)] += (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void add_assign_value_cond_b_a() { int *p = nullptr; (void)(fg_Int(g_a[(p = &t_Value, g_a[1])] += (g_b ? 1 : 2, (g_pStored = p, 0)))); } // C
void add_assign_value_cond_b_b() { int *p = nullptr; (void)(fg_Int(g_a[(g_pStored = p, 0)] += (g_b ? 1 : 2, (p = &t_Value, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void op_assign_plain_a() { int *p = nullptr; (void)(fg_CR((p = &t_Value, g_a[1])) = fg_C((g_pStored = p, 0))); } // C
void op_assign_plain_b() { int *p = nullptr; (void)(fg_CR((g_pStored = p, 0)) = fg_C((p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void op_assign_cond_b_a() { int *p = nullptr; (void)(fg_CR((p = &t_Value, g_a[1])) = fg_C((g_b ? 1 : 2, (g_pStored = p, 0)))); } // C
void op_assign_cond_b_b() { int *p = nullptr; (void)(fg_CR((g_pStored = p, 0)) = fg_C((g_b ? 1 : 2, (p = &t_Value, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void op_add_assign_plain_a() { int *p = nullptr; (void)(fg_CR((p = &t_Value, g_a[1])) += fg_C((g_pStored = p, 0))); } // C
void op_add_assign_plain_b() { int *p = nullptr; (void)(fg_CR((g_pStored = p, 0)) += fg_C((p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void op_add_assign_cond_b_a() { int *p = nullptr; (void)(fg_CR((p = &t_Value, g_a[1])) += fg_C((g_b ? 1 : 2, (g_pStored = p, 0)))); } // C
void op_add_assign_cond_b_b() { int *p = nullptr; (void)(fg_CR((g_pStored = p, 0)) += fg_C((g_b ? 1 : 2, (p = &t_Value, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void shift_plain_a() { int *p = nullptr; (void)((p = &t_Value, g_a[1]) << (g_pStored = p, 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void shift_plain_b() { int *p = nullptr; (void)((g_pStored = p, 0) << (p = &t_Value, g_a[1])); } // C
void shift_cond_b_a() { int *p = nullptr; (void)((p = &t_Value, g_a[1]) << (g_b ? 1 : 2, (g_pStored = p, 0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void shift_cond_b_b() { int *p = nullptr; (void)((g_pStored = p, 0) << (g_b ? 1 : 2, (p = &t_Value, g_a[1]))); } // C
void arguments_plain_a() { int *p = nullptr; (void)(fg_Two((p = &t_Value, g_a[1]), (g_pStored = p, 0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void arguments_plain_b() { int *p = nullptr; (void)(fg_Two((g_pStored = p, 0), (p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void arguments_cond_b_a() { int *p = nullptr; (void)(fg_Two((p = &t_Value, g_a[1]), (g_b ? 1 : 2, (g_pStored = p, 0)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void arguments_cond_b_b() { int *p = nullptr; (void)(fg_Two((g_pStored = p, 0), (g_b ? 1 : 2, (p = &t_Value, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void object_argument_plain_a() { int *p = nullptr; (void)(fg_CR((p = &t_Value, g_a[1])).f_One((g_pStored = p, 0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void object_argument_plain_b() { int *p = nullptr; (void)(fg_CR((g_pStored = p, 0)).f_One((p = &t_Value, g_a[1]))); } // C
void object_argument_cond_b_a() { int *p = nullptr; (void)(fg_CR((p = &t_Value, g_a[1])).f_One((g_b ? 1 : 2, (g_pStored = p, 0)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void object_argument_cond_b_b() { int *p = nullptr; (void)(fg_CR((g_pStored = p, 0)).f_One((g_b ? 1 : 2, (p = &t_Value, g_a[1])))); } // C
void explicit_object_plain_a() { int *p = nullptr; (void)(fg_ER((p = &t_Value, g_a[1])).f_One((g_pStored = p, 0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void explicit_object_plain_b() { int *p = nullptr; (void)(fg_ER((g_pStored = p, 0)).f_One((p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void explicit_object_cond_b_a() { int *p = nullptr; (void)(fg_ER((p = &t_Value, g_a[1])).f_One((g_b ? 1 : 2, (g_pStored = p, 0)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void explicit_object_cond_b_b() { int *p = nullptr; (void)(fg_ER((g_pStored = p, 0)).f_One((g_b ? 1 : 2, (p = &t_Value, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void explicit_object_template_plain_a() { int *p = nullptr; (void)(fg_ER((p = &t_Value, g_a[1])).f_T((g_pStored = p, 0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void explicit_object_template_plain_b() { int *p = nullptr; (void)(fg_ER((g_pStored = p, 0)).f_T((p = &t_Value, g_a[1]))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void explicit_object_template_cond_b_a() { int *p = nullptr; (void)(fg_ER((p = &t_Value, g_a[1])).f_T((g_b ? 1 : 2, (g_pStored = p, 0)))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void explicit_object_template_cond_b_b() { int *p = nullptr; (void)(fg_ER((g_pStored = p, 0)).f_T((g_b ? 1 : 2, (p = &t_Value, g_a[1])))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void new_place_init_plain_a() { int *p = nullptr; (void)(fg_CPT(new (fg_V((p = &t_Value, g_a[1]))) CC((g_pStored = p, 0), 0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void new_place_init_plain_b() { int *p = nullptr; (void)(fg_CPT(new (fg_V((g_pStored = p, 0))) CC((p = &t_Value, g_a[1]), 0))); } // C
void new_place_init_cond_b_a() { int *p = nullptr; (void)(fg_CPT(new (fg_V((p = &t_Value, g_a[1]))) CC((g_b ? 1 : 2, (g_pStored = p, 0)), 0))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:131: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void new_place_init_cond_b_b() { int *p = nullptr; (void)(fg_CPT(new (fg_V((g_pStored = p, 0))) CC((g_b ? 1 : 2, (p = &t_Value, g_a[1])), 0))); } // C
void new_place_size_plain_a() { int *p = nullptr; (void)(fg_IPT(new (fg_V((p = &t_Value, g_a[1]))) int[(g_pStored = p, 0)])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void new_place_size_plain_b() { int *p = nullptr; (void)(fg_IPT(new (fg_V((g_pStored = p, 0))) int[(p = &t_Value, g_a[1])])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void new_place_size_cond_b_a() { int *p = nullptr; (void)(fg_IPT(new (fg_V((p = &t_Value, g_a[1]))) int[(g_b ? 1 : 2, (g_pStored = p, 0))])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void new_place_size_cond_b_b() { int *p = nullptr; (void)(fg_IPT(new (fg_V((g_pStored = p, 0))) int[(g_b ? 1 : 2, (p = &t_Value, g_a[1]))])); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void captures_plain_a() { int *p = nullptr; (void)(fg_Take([x = (p = &t_Value, g_a[1]), y = (g_pStored = p, 0)] { return x + y; })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void captures_plain_b() { int *p = nullptr; (void)(fg_Take([x = (g_pStored = p, 0), y = (p = &t_Value, g_a[1])] { return x + y; })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void captures_cond_b_a() { int *p = nullptr; (void)(fg_Take([x = (p = &t_Value, g_a[1]), y = (g_b ? 1 : 2, (g_pStored = p, 0))] { return x + y; })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void captures_cond_b_b() { int *p = nullptr; (void)(fg_Take([x = (g_pStored = p, 0), y = (g_b ? 1 : 2, (p = &t_Value, g_a[1]))] { return x + y; })); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void atomic_plain_a() { int *p = nullptr; (void)(__atomic_fetch_add(fg_PR((p = &t_Value, g_a[1])), (g_pStored = p, 0), 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void atomic_plain_b() { int *p = nullptr; (void)(__atomic_fetch_add(fg_PR((g_pStored = p, 0)), (p = &t_Value, g_a[1]), 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void atomic_cond_b_a() { int *p = nullptr; (void)(__atomic_fetch_add(fg_PR((p = &t_Value, g_a[1])), (g_b ? 1 : 2, (g_pStored = p, 0)), 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
void atomic_cond_b_b() { int *p = nullptr; (void)(__atomic_fetch_add(fg_PR((g_pStored = p, 0)), (g_b ? 1 : 2, (p = &t_Value, g_a[1])), 0)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_pStored', which can outlive the expression and be used on another thread; refer to thread-
