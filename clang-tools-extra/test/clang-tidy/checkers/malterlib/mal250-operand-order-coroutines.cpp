// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter,malterlib-coroutine-unsafe-this,malterlib-coroutine-actor-reference,malterlib-coroutine-thread-local-reference,malterlib-continue-running-on-actor %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter,malterlib-coroutine-unsafe-this,malterlib-coroutine-actor-reference,malterlib-coroutine-thread-local-reference,malterlib-continue-running-on-actor %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The right side of an assignment, also of a compound one, runs before the left (DEFINITION 2.1.9a): what the left side reads is read after a suspension
// or a switch of actors on the right, and what the right side reads before one on the left. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency;
extern int g_a[4]; extern bool g_b; extern int g_n; TCFuture<int> fg_S(); int fg_Read(int const &); int &fg_Slot(int); struct CV { int m_v; CV &operator += (int); CV &operator = (int); };
struct CE { int f(this CE &, int); int g(int); }; CE &fg_E(int); thread_local int t_Value;
struct CX; struct CFrom { int m_i; CFrom(CX const &); }; struct CRefTo { int m_i; }; struct CXBase { int m_v = 0; int f_OfBase(this CXBase, int); };
struct CX : CXBase { int f_Value(this CX, int); template <typename T> int f_Deduced(this T, int); int f_Number(this int const &, int); int f_Made(this CFrom const &, int); int f_MadeMoved(this CFrom &&, int); int f_Given(this CRefTo &, int); int f_Ref(this CX const &, int); int f_Moved(this CX &&, int); int f_RefBase(this CXBase const &, int); template <typename T> int f_Forward(this T &&, int); int operator ()(this CX, int); operator int() const; operator CRefTo &() const; }; CX &fg_X(int); thread_local CX t_X;

// malterlib-coroutine-reference-parameter
TCFuture<int> p01(int const &_v) { g_a[fg_Read(_v)] += co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: TCFuture coroutine 'p01' uses '_v' after a suspension, but it takes it as 'const int &', which refers to data the caller owns, which can be gone by th
TCFuture<int> p02(int const &_v) { g_a[co_await fg_S()] += fg_Read(_v); co_return 0; } // C
TCFuture<int> p03(int const &_v) { g_a[fg_Read(_v)] = co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: TCFuture coroutine 'p03' uses '_v' after a suspension, but it takes it as 'const int &', which refers to data the caller owns, which can be gone by th
TCFuture<int> p04(int const &_v) { g_a[co_await fg_S()] = fg_Read(_v); co_return 0; } // C
TCFuture<int> p05(int const &_v) { fg_Slot(fg_Read(_v)) |= g_b ? co_await fg_S() : 1; co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: TCFuture coroutine 'p05' uses '_v' after a suspension, but it takes it as 'const int &', which refers to data the caller owns, which can be gone by th
TCFuture<int> p06(int const &_v) { fg_Slot(g_b ? co_await fg_S() : 1) |= fg_Read(_v); co_return 0; } // C
TCFuture<int> p07(int const &_v) { fg_Slot(fg_Read(_v)) -= (g_b && co_await fg_S()); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: TCFuture coroutine 'p07' uses '_v' after a suspension, but it takes it as 'const int &', which refers to data the caller owns, which can be gone by th
TCFuture<int> p08(int const &_v) { fg_Slot((g_b && co_await fg_S())) -= fg_Read(_v); co_return 0; } // C
TCFuture<int> p09(int &_v) { _v += co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: TCFuture coroutine 'p09' uses '_v' after a suspension, but it takes it as 'int &', which refers to data the caller owns, which can be gone by then; us
TCFuture<int> p10(int &_v) { _v = co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: TCFuture coroutine 'p10' uses '_v' after a suspension, but it takes it as 'int &', which refers to data the caller owns, which can be gone by then; us
TCFuture<int> p11(CV &_v) { _v.m_v <<= co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: TCFuture coroutine 'p11' uses '_v' after a suspension, but it takes it as 'CV &', which refers to data the caller owns, which can be gone by then; use
TCFuture<int> p12(CV &_v) { _v += co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: TCFuture coroutine 'p12' uses '_v' after a suspension, but it takes it as 'CV &', which refers to data the caller owns, which can be gone by then; use
TCFuture<int> p13(CV &_v) { _v = co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: TCFuture coroutine 'p13' uses '_v' after a suspension, but it takes it as 'CV &', which refers to data the caller owns, which can be gone by then; use
TCFuture<int> p14(int *_p) { *_p += co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: TCFuture coroutine 'p14' uses '_p' after a suspension, but it takes it as 'int *', which refers to data the caller owns, which can be gone by then; us
TCFuture<int> p15(int &_v) { int n = 0; n += _v; n += co_await fg_S(); co_return n; } // C
TCFuture<int> p16(int &_v) { _v += 1; _v = 2; co_await fg_S(); co_return 0; } // C

// malterlib-coroutine-unsafe-this
struct CObject { int m_v = 0;
	TCFuture<int> o01() { g_a[fg_Read(m_v)] += co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: TCFuture coroutine 'o01' is a member of 'CObject', which is not an actor, and uses its object after a suspension, when it may be gone; derive 'CObject
	TCFuture<int> o02() { g_a[co_await fg_S()] += fg_Read(m_v); co_return 0; } // C
	TCFuture<int> o03() { g_a[fg_Read(m_v)] = co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: TCFuture coroutine 'o03' is a member of 'CObject', which is not an actor, and uses its object after a suspension, when it may be gone; derive 'CObject
	TCFuture<int> o04() { g_a[co_await fg_S()] = fg_Read(m_v); co_return 0; } // C
	TCFuture<int> o05() { m_v += co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: TCFuture coroutine 'o05' is a member of 'CObject', which is not an actor, and uses its object after a suspension, when it may be gone; derive 'CObject
	TCFuture<int> o06() { m_v = co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: TCFuture coroutine 'o06' is a member of 'CObject', which is not an actor, and uses its object after a suspension, when it may be gone; derive 'CObject
	TCFuture<int> o07() { this->m_v *= g_b ? co_await fg_S() : 1; co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: TCFuture coroutine 'o07' is a member of 'CObject', which is not an actor, and uses its object after a suspension, when it may be gone; derive 'CObject
};

// malterlib-coroutine-actor-reference
struct CMine : CActor { NMib::NContainer::TCVector<int> mp_Items; int mp_v = 0;
	TCFuture<int> a01() { int &r = mp_Items[0]; g_a[fg_Read(r)] += co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor can change or erase the data; look it up a
	TCFuture<int> a02() { int &r = mp_Items[0]; g_a[co_await fg_S()] += fg_Read(r); co_return 0; } // C
	TCFuture<int> a03() { int &r = mp_Items[0]; g_a[fg_Read(r)] = co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor can change or erase the data; look it up a
	TCFuture<int> a04() { int &r = mp_Items[0]; g_a[co_await fg_S()] = fg_Read(r); co_return 0; } // C
	TCFuture<int> a05() { mp_Items[0] += co_await fg_S(); co_return 0; } // C looked up after
	TCFuture<int> a06() { mp_Items[0] = co_await fg_S(); co_return 0; } // C
	TCFuture<int> a07() { int &r = mp_Items[0]; r += co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'r' refers into the data of the actor and is used after a suspension, during which other calls of the actor can change or erase the data; look it up a
};

// malterlib-coroutine-thread-local-reference
TCFuture<int> t01() { int &r = t_Value; g_a[fg_Read(r)] += co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> t02() { int &r = t_Value; g_a[co_await fg_S()] += fg_Read(r); co_return 0; } // C
TCFuture<int> t03() { int &r = t_Value; g_a[fg_Read(r)] = co_await fg_S(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> t04() { int &r = t_Value; g_a[co_await fg_S()] = fg_Read(r); co_return 0; } // C
TCFuture<int> t05() { t_Value += co_await fg_S(); co_return 0; } // C gotten after
TCFuture<int> t06() { *&t_Value -= g_b ? co_await fg_S() : 1; co_return 0; } // C
TCFuture<int> t07() { fg_Slot(fg_Read(t_Value)) = co_await fg_S(); co_return 0; } // C
TCFuture<int> t08() { int &r = t_Value; fg_E(fg_Read(r)).f(co_await fg_S()); co_return 0; } // W an explicit object: before the arguments by [expr.call], after them as clang generates it for Windows
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> t09() { int &r = t_Value; fg_E(co_await fg_S()).f(fg_Read(r)); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> t10() { int &r = t_Value; fg_E(fg_Read(r)).g(co_await fg_S()); co_return 0; } // C its twin with an implicit one
// An explicit object. One that its parameter is made from is copied or converted with the other parameters, before or after the suspension ([expr.call]).
TCFuture<int> x01() { CX &r = t_X; r.f_Value(co_await fg_S()); co_return 0; } // W by value
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x02() { CX *r = &t_X; r->f_Value(co_await fg_S()); co_return 0; } // W through a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x03() { CX &r = t_X; r.f_Deduced(co_await fg_S()); co_return 0; } // W deduced
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x04() { CX &r = t_X; r.f_OfBase(co_await fg_S()); co_return 0; } // W of a base
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x05() { CX &r = t_X; r.f_Number(co_await fg_S()); co_return 0; } // W a reference to a temporary that a conversion gives
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x06() { CX &r = t_X; r.f_Made(co_await fg_S()); co_return 0; } // W a reference to a temporary that a constructor makes
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x07() { CX &r = t_X; r.f_MadeMoved(co_await fg_S()); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x08() { CX &r = t_X; r.f_Given(co_await fg_S()); co_return 0; } // W a reference that a conversion gives
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x09() { CX &r = t_X; r.operator ()(co_await fg_S()); co_return 0; } // W an operator by its name
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x10() { CX &r = t_X; r.f_Value(g_b ? co_await fg_S() : 1); co_return 0; } // W a branch
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x11() { CX &r = t_X; r.f_Ref(co_await fg_S()); co_return 0; } // W the object itself, used where the function runs
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x12() { CX &r = t_X; r.f_Value(1); co_await fg_S(); co_return 0; } // C copied before
TCFuture<int> x13() { int &r = t_X.m_v; fg_X(fg_Read(r)).f_Ref(co_await fg_S()); co_return 0; } // W what names an object that is bound is before the arguments by [expr.call], but clang runs it after them for Windows targets
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x14() { int &r = t_X.m_v; fg_X(fg_Read(r)).f_RefBase(co_await fg_S()); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x15() { int &r = t_X.m_v; fg_X(fg_Read(r)).f_Forward(co_await fg_S()); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x16() { int &r = t_X.m_v; static_cast<CX &&>(fg_X(fg_Read(r))).f_Moved(co_await fg_S()); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe
TCFuture<int> x17() { int &r = t_X.m_v; (&fg_X(fg_Read(r)))->f_Ref(co_await fg_S()); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'r' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspe

// malterlib-continue-running-on-actor
struct COther : CActor { int m_v = 0;
	TCFuture<int> s01(TCActor<CActor> o) { g_a[fg_Read(m_v)] += (co_await fg_ContinueRunningOnActor(o), 1); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: the object of the actor is used after 'fg_ContinueRunningOnActor' moved the coroutine to another actor, where using it races with its own actor [malte
	TCFuture<int> s02(TCActor<CActor> o) { g_a[(co_await fg_ContinueRunningOnActor(o), 1)] += m_v; co_return 0; } // C
	TCFuture<int> s03(TCActor<CActor> o) { auto h = fg_ThisActor(this); co_await fg_ContinueRunningOnActor(o); m_v += (co_await fg_ContinueRunningOnActor(h), 1); co_return 0; } // C
	TCFuture<int> s04(TCActor<CActor> o) { auto h = fg_ThisActor(this); co_await fg_ContinueRunningOnActor(o); m_v = (co_await fg_ContinueRunningOnActor(h), 1); co_return 0; } // C
	TCFuture<int> s05(TCActor<CActor> o) { auto h = fg_ThisActor(this); co_await fg_ContinueRunningOnActor(o); g_a[(co_await fg_ContinueRunningOnActor(h), 1)] += m_v; co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: the object of the actor is used after 'fg_ContinueRunningOnActor' moved the coroutine to another actor, where using it races with its own actor [malte
	TCFuture<int> s06(TCActor<CActor> o) { auto h = fg_ThisActor(this); co_await fg_ContinueRunningOnActor(o); g_a[(co_await fg_ContinueRunningOnActor(h), 1)] = m_v; co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:159: warning: the object of the actor is used after 'fg_ContinueRunningOnActor' moved the coroutine to another actor, where using it races with its own actor [malte
};
