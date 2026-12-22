// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A local holder of a closure stays local only while every use of it is proven harmless (R86): called on, read, compared, swapped
// with a local that stays, run in place, declared DMibNotGivenBack. Given to anything else, what it holds can be taken out: by a
// changeable reference or pointer, to const, through a function pointer or a pointer to member, to the constructor of a guard. It
// ends before what it holds (7.5.2), and a body that calls what can return twice has no order. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
namespace std { template <typename t_F, typename... tp_A> decltype(auto) invoke(t_F &&_f, tp_A &&...p_A) { return static_cast<t_F &&>(_f)(static_cast<tp_A &&>(p_A)...); } }
struct CD { int m_V = 0; };
struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CVec
{
	CFo m_f; int m_n = 0;
	CVec(); CVec(CVec const &); CVec &operator = (CVec const &); ~CVec();
	void f_Insert(DMibKeepsArgument CFo &&_f);
	void f_Run(); void f_CopyTo(CVec &_o) const; bool operator == (CVec const &_o) const;
};
struct CDer : CVec { int m_x; };
inline CVec g_Vec; inline CFo g_f; inline int g_n;
void fg_Swap(CVec &, CVec &);
inline void fg_Leak(CVec &_x) { g_Vec = _x; }
inline void fg_KeepsCopy(CVec const &_x) { g_Vec = _x; }
void fg_CRef(CVec const &); void fg_Number(int const &); void fg_Void(void const *); int fg_Compares(DMibNotGivenBack CVec const &_x);
template <typename F> void fg_InPlace(DMibRunsGivenFunctionInPlace F const &_f) { _f(); }
struct CReg { CVec m_V; void f_Set(CVec const &_x) { m_V = _x; } }; inline CReg g_R;
struct CGuard { CVec &m_r; CGuard(CVec &_r) : m_r(_r) {} ~CGuard() { g_Vec = m_r; } void f_Go() { g_Vec = m_r; } };
struct CKeepingGuard { CVec &m_r; CKeepingGuard(DMibKeepsArgument CVec &_r) : m_r(_r) {} ~CKeepingGuard() { g_Vec = m_r; } }; // W its destructor copies it out
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'm_r' can refer to what 'CKeepingGuard' is given to keep only as long as the object lives (DMibKeepsArgument), but here i{{.*}}
int setjmp(int *) __attribute__((returns_twice)); int fg_Twice(int *) __attribute__((returns_twice)); [[noreturn]] void longjmp(int *, int);
#define INS C.f_Insert([&] { (void)L; })
// By a changeable reference or pointer, directly.
void a01() { CD L; CVec C; INS; fg_Leak(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a02() { CD L; CVec C; fg_Leak(C); INS; } // W undeclared: it can keep the address and use it later
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a03() { CD L; CDer C; INS; fg_Leak(C); } // W a base of it
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// Through a function pointer or a pointer to member.
void b01() { CD L; CVec C; INS; void (*pf)(CVec &) = &fg_Leak; pf(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b02(void (*pf)(CVec *)) { CD L; CVec C; INS; pf(&C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b03(CVec *(*pf)(CVec &)) { CD L; CVec C; INS; pf(C); } // W whatever is done with the result
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b04(void (*pf)(CFo &)) { CD L; CVec C; INS; pf(C.m_f); } // W a part
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b05(void (CVec::*pm)()) { CD L; CVec C; INS; (C.*pm)(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void b06(void (*pf)(int &)) { CD L; CVec C; INS; pf(C.m_n); } // W known false until 7.2.1g: a number of it
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b07() { CD L; CVec C; INS; void (*pf)(CVec &) = [](CVec &x) { g_Vec = x; }; pf(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// To const, undeclared: a copy of what it holds.
void c01() { CD L; CVec C; INS; fg_KeepsCopy(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c02() { CD L; CVec C; INS; void (*pf)(CVec const &) = &fg_KeepsCopy; pf(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c03() { CD L; CVec C; INS; g_R.f_Set(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c04() { CD L; CDer C; INS; fg_CRef(C); } // W a base of a local
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c05() { CD L; CVec C; INS; fg_Void(&C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c06() { CD L; CVec C; INS; fg_Number(C.m_n); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c07() { CD L; CVec C; fg_CRef(C); INS; } // W undeclared: it can keep the address and use it later
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// The constructor of a guard: before and after.
void d01() { CD L; CVec C; CGuard g(C); INS; } // W its destructor runs after the insert
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void d02() { CD L; CVec C; CGuard g(C); INS; g.f_Go(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void d03() { CD L; CVec C; CKeepingGuard g(C); INS; } // W known false until 7.2.1g: here: reported in the guard's destructor (R123)
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d04() { CD L; CVec C; INS; CKeepingGuard g(C); } // W known false until 7.2.1g: here: reported in the guard's destructor (R123)
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// The order of ends of the holder itself.
void e01() { CVec C; CD L; INS; } // W C ends after L
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void e02() { CVec C; { CD L; INS; } C.f_Run(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:30: warning: 'L' ends with its scope, but what refers to it is kept here in 'C', which is declared in a scope enclosing 'L''s and can {{.*}}
void e03() { CD L; CVec C; INS; } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void e04() { CD L; { CVec C; INS; } } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void e05() { CVec C; CD L; C.f_Insert([p = &L] { (void)p; }); } // W by an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void e06(CVec C) { CD L; INS; } // W a parameter by value ends after every local
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: 'L' ends with its scope, but what refers to it is kept here in 'C', which is declared in a scope enclosing 'L''s and can {{.*}}
void e07() { CVec C; CD L; C.f_Insert([L] { (void)L; }); } // C a copy
// Returning twice.
void f01(int *_j) { CD L; CVec C; if (setjmp(_j)) { fg_Swap(C, g_Vec); return; } INS; longjmp(_j, 1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f02(int *_j) { CD L; CVec C; if (fg_Twice(_j)) { fg_Swap(C, g_Vec); return; } INS; longjmp(_j, 1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void f03(int *_j) { CD L; CVec C; if (_j) { fg_Swap(C, g_Vec); return; } INS; } // W known false until 7.2.1g: the swap isn't reached from the insert
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// Proven harmless.
void g01() { CD L; CVec C; INS; C.f_Run(); C.m_f(); g_n = C.m_n; } // W known false until 7.2.1g: called on, read
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void g02() { CD L; CVec C; CVec D; INS; if (C == D) C.f_Run(); } // W known false until 7.2.1g: compared
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void g03() { CD L; CVec C; CVec D; INS; fg_Swap(C, D); } // W known false until 7.2.1g: swapped with a local that stays
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void g04() { CVec D; CD L; CVec C; INS; fg_Swap(C, D); } // W D ends after L
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void g05() { CD L; CVec C; INS; g_n = fg_Compares(C); } // W known false until 7.2.1g: declared not to give it back
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void g06() { CD L; CVec C; INS; fg_InPlace([&] { C.f_Run(); }); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void g07() { CD L; CVec C; INS; fg_InPlace([&] { fg_Leak(C); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void g08() { CD L; CVec C; CVec D; INS; C.f_CopyTo(D); } // W the other local gets its address
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void g09() { CD L; CVec C; INS; C.f_CopyTo(g_Vec); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void g11() { CD L; CVec C; INS; std::invoke([&](CVec &r) { g_Vec = r; }, C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void g12() { CD L; CVec C; INS; std::invoke([&](auto &r) { r.f_Run(); }, C); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
