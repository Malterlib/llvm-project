// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The end of a local function object of a listed type (SynchronousFunctionTypes) that is declared before what it refers to ends what
// the closures it was given capture, and nothing else (7.5.2, R46, R307): a captured reference or pointer reads nothing there. Given
// anything whose captures can't be told, its end may read.
#define DMibKeepsArgument [[clang::annotate("malterlib-keeps-argument")]]
namespace NMib::NFunction { template <typename t_F> struct TCFunction; template <typename t_R, typename... tp_A> struct TCFunction<t_R (tp_A...)> { TCFunction(); TCFunction(TCFunction const &); TCFunction(TCFunction &&); template <typename t_F> requires (!__is_same(__remove_cvref(t_F), TCFunction)) TCFunction(DMibKeepsArgument t_F &&_f) : m_p(nullptr) {} TCFunction &operator = (TCFunction const &); TCFunction &operator = (TCFunction &&); template <typename t_F> requires (!__is_same(__remove_cvref(t_F), TCFunction)) TCFunction &operator = (DMibKeepsArgument t_F &&_f) { return *this; } ~TCFunction(); t_R operator () (tp_A...) const; void f_Clear(); explicit operator bool () const; void *m_p; }; }
using NMib::NFunction::TCFunction;
struct CObj { int m_n = 0; }; struct CReads { CObj const *m_p = nullptr; void f_Set(DMibKeepsArgument CObj const *_p); ~CReads(); }; struct CText { CText(); CText(CText const &); ~CText(); char *m_p; }; extern TCFunction<void ()> g_f; TCFunction<void ()> fg_Make(); void fg_Fill(TCFunction<void ()> &_f); void fg_Look(TCFunction<void ()> const &_f); bool fg_Is();
void a01() { TCFunction<void ()> f; CObj O; f = [&] { ++O.m_n; }; f(); } // C a captured reference
void a02() { TCFunction<void (int)> fAgain; auto fFind = [&](int _n) { if (_n) fAgain(_n - 1); }; fAgain = fFind; fFind(3); } // C it refers to a closure that is declared after it
void a03() { TCFunction<void ()> f; CObj O; CText T; f = [p = &O, T] { (void)p; }; } // C a pointer, and a text by value
void a04() { TCFunction<void ()> f; CObj O; if (fg_Is()) f = [&] { ++O.m_n; }; else f = [p = &O] { (void)p; }; } // ? each of what it is given: reported where they are captured, as before this rule (R248)
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'O' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:94: warning: 'O' ends with its scope, but a view of it (its address, a re{{.*}}
void a05() { TCFunction<void ()> f; CObj O; CReads R; R.f_Set(&O); f = [R] { (void)R; }; } // W a capture by value whose end reads it
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void a06() { TCFunction<void ()> f; CObj O; auto l = [&] { ++O.m_n; }; f = g_f; f = l; } // W also given one from elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void a07() { TCFunction<void ()> f; fg_Fill(f); CObj O; auto l = [&] { ++O.m_n; }; f = l; } // W it can have been given another
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'O' ends with its scope, but a view of it (its address, a re{{.*}}
void a08() { TCFunction<void ()> f = fg_Make(); CObj O; auto l = [&] { ++O.m_n; }; f = l; } // W made of a call's result
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void a09(TCFunction<void ()> _f) { TCFunction<void ()> f; CObj O; auto l = [&] { ++O.m_n; }; f = l; f = _f; } // W a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void a10() { TCFunction<void ()> f; CObj O; auto g = [&] { f = g_f; }; auto l = [&] { ++O.m_n; }; f = l; g(); } // W given one in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void a11() { TCFunction<void ()> f; TCFunction<void ()> *p = &f; CObj O; auto l = [&] { ++O.m_n; }; f = l; *p = g_f; } // W by its address
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'O' ends with its scope, but a view of it (its address, a re{{.*}}
// Only where nothing else can still call it (R316): a guard that ends after what it captures runs it then.
struct CGuard { CGuard(); template <typename t_F> CGuard(DMibKeepsArgument t_F &&_f) : m_p(nullptr) {} CGuard(CGuard &&); ~CGuard(); void *m_p; }; struct CMakes { template <typename t_F> CGuard operator / (t_F &&_f) const { return CGuard(); } }; extern CMakes g_OnScopeExit; template <typename t_F> void fg_Later(DMibKeepsArgument t_F &&_f) {} template <typename t_F> void fg_Now([[clang::annotate("malterlib-runs-given-function-in-place")]] t_F &&_f) { _f(); }
void b01() { TCFunction<void ()> f; auto g = g_OnScopeExit / [&] { f(); }; CObj O; auto l = [&] { ++O.m_n; }; f = l; } // W the guard, which ends after O, calls it
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'O' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'f' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:94: warning: 'O' ends with its scope, but a view of it (its address, a re{{.*}}
void b02() { TCFunction<void ()> f; CObj O; auto g = g_OnScopeExit / [&] { f(); }; auto l = [&] { ++O.m_n; }; f = l; } // ? right, the guard ends first: reported as on the pushed head, where the closures capture (R248)
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'O' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'f' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:94: warning: 'O' ends with its scope, but a view of it (its address, a re{{.*}}
void b03() { TCFunction<void ()> f; CObj O; auto l = [&] { ++O.m_n; }; f = l; } // C given to nothing
void b04() { TCFunction<void ()> f; auto c = [&] { f(); }; CGuard g(c); CObj O; auto l = [&] { ++O.m_n; }; f = l; } // W by a closure in a local
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void b05() { TCFunction<void ()> f; auto c = [&] { f(); }; auto g = g_OnScopeExit / [&] { c(); }; CObj O; auto l = [&] { ++O.m_n; }; f = l; } // W by a closure in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'O' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'f' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:86: warning: 'c' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:117: warning: 'O' ends with its scope, but a view of it (its address, a re{{.*}}
void b06() { TCFunction<void ()> f; TCFunction<void ()> h; h = [&] { f(); }; auto g = g_OnScopeExit / [&] { h(); }; CObj O; auto l = [&] { ++O.m_n; }; f = l; } // W by another function object
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'O' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:104: warning: 'f' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:104: warning: 'h' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:135: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void b07() { TCFunction<void ()> f; fg_Later([&] { f(); }); CObj O; auto l = [&] { ++O.m_n; }; f = l; } // W kept elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'O' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'f' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:47: warning: 'O' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:47: warning: 'f' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-5]]:79: warning: 'O' ends with its scope, but a view of it (its address, a re{{.*}}
void b08() { TCFunction<void ()> f; CObj O; auto l = [&] { ++O.m_n; }; f = l; fg_Now([&] { f(); }); [&] { f(); }(); } // C run where it is given
void b09() { TCFunction<void ()> f; auto c = [&] { f(); }; CObj O; auto l = [&] { ++O.m_n; }; f = l; c(); } // C a closure that is only called
void b10() { TCFunction<void ()> f; TCFunction<void ()> h; h = [&] { f(); }; CObj O; auto l = [&] { ++O.m_n; }; f = l; h(); } // C a function object that is only called
void b11() { TCFunction<void ()> f; auto g = g_OnScopeExit / [f] { f(); }; CObj O; auto l = [&] { ++O.m_n; }; f = l; } // ? the guard has a copy from before
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'O' ends with its scope, but a view of it (its address, a re{{.*}}

// Only what can run something at its own end can call it (R319): a closure and a function object that hold another run nothing.
void c01() { TCFunction<void ()> h; TCFunction<void ()> f; CObj O; auto l = [&] { ++O.m_n; }; h = l; f = h; } // C given another function object
void c02() { TCFunction<void ()> f; CObj O; TCFunction<void ()> h; auto l = [&] { ++O.m_n; }; h = l; f = [h] { h(); }; } // C given a closure that holds one by value
void c03() { TCFunction<void ()> f; CObj O; TCFunction<void ()> h; auto l = [&] { ++O.m_n; }; h = l; f = [g = h] { g(); }; } // C by an init capture
void c04() { TCFunction<void ()> f; CObj O; TCFunction<void ()> h; auto l = [&] { ++O.m_n; }; h = l; f = [&h] { h(); }; } // C by reference
void c05() { TCFunction<void ()> f; CObj O; CReads R; R.f_Set(&O); TCFunction<void ()> h; h = [R] { (void)R; }; f = h; } // W the one it is given holds what reads it
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void c06() { TCFunction<void ()> f; TCFunction<void ()> h; auto g = g_OnScopeExit / [&] { h(); }; CObj O; auto l = [&] { ++O.m_n; }; f = l; h = f; } // W a guard calls the one that is given it
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'h' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:117: warning: 'O' ends with its scope, but a view of it (its address, a re{{.*}}
void c07() { TCFunction<void ()> f; TCFunction<void ()> h; h = g_f; CObj O; auto l = [&] { ++O.m_n; }; f = l; f = h; } // W given one that isn't told
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void c08() { TCFunction<void ()> f; CObj O; CReads R; R.f_Set(&O); TCFunction<void ()> h; h = [R] { (void)R; }; f = [h] { h(); }; } // ? known miss on every head: two captures deep
