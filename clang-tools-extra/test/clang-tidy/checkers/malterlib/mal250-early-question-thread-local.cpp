// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// The check asks first whether any thread-local data can be in a body, from its code and the code of all it names. One body for each way the data comes into one that doesn't name it itself. (W: reported. C: not.)
#include "malterlib-concurrency.h"
thread_local int t_X; int g_X; int *g_p; void *g_pv; struct CI { int *m_p; int m_n = 0; };
struct CThreadLocalTest { int m_v = 0; int *f_P() { return &m_v; } }; static CThreadLocalTest *g_t; // on ThreadLocalTypes
// What a constructor gives a member.
struct C01 { CI m_i; C01() : m_i{&t_X} {} }; void a01() { C01 s; g_p = s.m_i.m_p; } // W braces
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
struct C02 { CI m_i; C02() : m_i(&t_X, 1) {} }; void a02() { C02 s; g_p = s.m_i.m_p; } // W parentheses
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
struct C03 { CI m_i; C03(int _n) : m_i{&t_X, _n} {} }; void a03() { C03 s(1); g_p = s.m_i.m_p; } // W beside an argument
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:85: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
struct C04 { C01 m_s; }; void a04() { C04 s; g_p = s.m_s.m_i.m_p; } // W a level further
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
struct C05 { CI m_i{&t_X}; C05() {} }; void a05() { C05 s; g_p = s.m_i.m_p; } // W a default member initializer, by a constructor of its own
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
struct C06 { CI m_i{&t_X}; }; void a06() { C06 s; g_p = s.m_i.m_p; } // W by the compiler's
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
template <typename T> struct TC07 { CI m_i; TC07() : m_i{&t_X} {} }; void a07() { TC07<int> s; g_p = s.m_i.m_p; } // W a template's
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:102: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
struct C08 { CI m_i; C08(int *_p = &t_X) : m_i{_p} {} }; void a08() { C08 s; g_p = s.m_i.m_p; } // W a default argument
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: a pointer to thread-local data is stored in the 'C08' made of it, which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:84: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
struct C09 { CI m_i; C09() : m_i{&g_X} {} }; void a09() { C09 s; g_p = s.m_i.m_p; } // C another variable
// What a function gives back.
int *fg_10() { return &t_X; } void a10() { g_p = fg_10(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so what it is given to can't tell it is thread-local data; return the thread-local type, or a copy [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
int *fg_11() { return fg_10(); } void a11() { g_p = fg_11(); } // W by another
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so what it is given to can't tell it is thread-local data; return the thread-local type, or a copy [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
int &fg_12() { return t_X; } void a12() { g_p = &fg_12(); } // W a reference
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a reference to thread-local data is returned as a type that isn't a reference to a thread-local type, so what it is given to can't tell it is thread-local data; return the thread-local type, or a copy [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
void *fg_13() { return &g_t; } void a13() { g_pv = *(void **)fg_13(); } // W a slot that holds it, a level down
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: a pointer to thread-local data is stored in the variable 'g_pv', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
struct CB14 { virtual void *f_Slot() { return nullptr; } }; struct CD14 : CB14 { void *f_Slot() override { return &g_t; } };
void a14(CB14 &_b) { g_pv = *(void **)_b.f_Slot(); } // W by an override of what is called
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: a pointer to thread-local data is stored in the variable 'g_pv', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
template <typename T> int *fg_15() { return &t_X; } void a15() { g_p = fg_15<int>(); } // W a template's
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so what it is given to can't tell it is thread-local data; return the thread-local type, or a copy [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
void a16() { int *(*pf)() = &fg_10; g_p = pf(); } // W through a pointer to the function
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
struct C17 { int *operator()() const { return &t_X; } operator int *() const { return &t_X; } }; void a17() { C17 s; g_p = s(); } void b17() { C17 s; g_p = s; } // W operators
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so what it is given to can't tell it is thread-local data; return the thread-local type, or a copy [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:87: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so what it is given to can't tell it is thread-local data; return the thread-local type, or a copy [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-3]]:124: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-4]]:157: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
int *fg_18(int *_p = &t_X) { return _p; } void a18() { g_p = fg_18(); } // W a default argument
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
int *fg_19() { return &g_X; } void a19() { g_p = fg_19(); } // C
int *fg_20(int _n) { return _n ? fg_20(_n - 1) : &g_X; } void a20() { g_p = fg_20(1); } // C a recursion
int *fg_22(int); int *fg_21(int _n) { return _n ? fg_22(_n - 1) : &g_X; } int *fg_22(int _n) { return _n ? fg_21(_n - 1) : &t_X; } void a21() { g_p = fg_21(1); } // W a recursion of two, by the other
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so what it is given to can't tell it is thread-local data; return the thread-local type, or a copy [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:103: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so what it is given to can't tell it is thread-local data; return the thread-local type, or a copy [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-3]]:151: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
// What a variable outside holds.
int &g_23 = t_X; void a23() { g_p = &g_23; } // W a reference to it
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: a reference to thread-local data is stored in the variable 'g_23', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
auto g_24 = [] { return &t_X; }; void a24() { g_p = g_24(); } // W a closure
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so what it is given to can't tell it is thread-local data; return the thread-local type, or a copy [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
int &g_25 = g_X; void a25() { g_p = &g_25; } // C
// What a closure in the body does.
void a26() { int *p = nullptr; auto f = [&](auto) { p = &t_X; }; f(1); g_p = p; } // W a generic one's instance
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
void a27() { g_p = [] { return &t_X; }(); } // W called where it is
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:32: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so what it is given to can't tell it is thread-local data; return the thread-local type, or a copy [malterlib-thread-local-storage]
void a28() { auto f = [p = fg_10()] { return p; }; g_p = f(); } // W an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so what it is given to can't tell it is thread-local data; return the thread-local type, or a copy [malterlib-thread-local-storage]
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
// By its type alone.
void a29(CThreadLocalTest *_p) { g_pv = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the variable 'g_pv', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
CThreadLocalTest &fg_30(); void a30() { g_p = fg_30().f_P(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used on another thread; refer to thread-local data only from locals and parameters, and get it again where it is used [malterlib-thread-local-storage]
// The flow engine of this check, which asks its own first: a function declared so, its own return, its address.
DMibReturnsThreadLocal int *t01() { return &g_X; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 't01' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), but what it returns here may not be; return only a 'thread_local' variable, what a function declared so gives, or a part of those [malterlib-thread-local-storage]
DMibReturnsThreadLocal int *t02(); using FP = int *(*)(); FP g_f1 = t02; // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 't02' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), but a pointer to it leaves the function here, and what a call through it gives isn't known to be; call it directly or through a local, or drop the annotation explicitly (fg_Unannotated) [malterlib-thread-local-storage]
void fg_F(FP _f); void t03() { fg_F(t02); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 't02' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), but a pointer to it leaves the function here, and what a call through it gives isn't known to be; call it directly or through a local, or drop the annotation explicitly (fg_Unannotated) [malterlib-thread-local-storage]
