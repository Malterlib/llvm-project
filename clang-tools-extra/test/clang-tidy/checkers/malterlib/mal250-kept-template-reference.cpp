// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// What a keeping parameter that names a template parameter keeps: by value, by `T const &` or `T &&` what a copy of the argument
// refers to; by a `T &` that isn't to const, which isn't given to be copied, the argument itself (a guard over what it locks).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
template <typename t_C> struct TCLock { TCLock(DMibKeepsArgument t_C &_r); ~TCLock(); t_C *m_p; };
template <typename t_C> struct TCVec { TCVec(); ~TCVec(); void f_Add(DMibKeepsArgument t_C const &_v); void f_Remove(int _i); t_C *m_p; };
template <typename t_C> struct TCBox { TCBox(DMibKeepsArgument t_C &&_v); TCBox(DMibKeepsArgument t_C const &_v); ~TCBox(); t_C m_v; };
template <typename tf_C> void fg_Register(DMibKeepsArgument tf_C &_r);
template <typename tf_C> void fg_Copy(DMibKeepsArgument tf_C const &_r);
template <typename tf_C> void fg_Value(DMibKeepsArgument tf_C _r);
TCLock<int> *a3() { int n = 1; return new TCLock<int>(n); } // W on the heap
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'n' ends with its scope
void a4() { CD D; TCLock<CD> Lock(D); } // C a local guard
void a5() { CD D; fg_Register(D); } // W kept by a function
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'D' ends with its scope
void a11() { CD D; fg_Copy(D); fg_Value(D); } // C a copy of a plain value
void a12() { CD D; TCVec<CD> Vec; Vec.f_Add(D); TCBox<CD> Box(D); } // C
struct A13 { TCVec<CD> m_Vec; CD m_D; void f() { m_Vec.f_Add(m_D); } }; // C the container copies it
void a6() { CD D; fg_Copy(&D); } // W a copy of a pointer refers to it
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'D' ends with its scope
#define KC [[clang::annotate("malterlib-keeps-copy-of-argument")]]
template <typename tf_C> void fg_Both(DMibKeepsArgument KC tf_C &_r);
template <typename... tfp_C> void fg_Pack(DMibKeepsArgument tfp_C &...p_r);
template <typename... tfp_C> void fg_PackCopy(DMibKeepsArgument tfp_C const &...p_r);
template <typename t_C> struct TCRef { template <typename tf_C> TCRef(DMibKeepsArgument tf_C &_r, int); ~TCRef(); void *m_p; };
void b1() { CD D; fg_Both(D); } // C declared to keep a copy
void b2() { CD D; int n = 0; fg_Pack(n, D); } // W both, through a pack
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'n' ends with its scope, but what is kept here refers to it {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'D' ends with its scope, but what is kept here refers to it {{.*}}
void b3() { CD D; fg_PackCopy(D); } // C copies
void b4() { CD const D; fg_Register(D); } // W a constant given to `T &`
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'D' ends with its scope, but what is kept here refers to it {{.*}}
void b5(CD &_r) { fg_Register(_r); } // C what a reference parameter refers to is the caller's
void b6() { static CD D; fg_Register(D); } // C static
TCRef<int> *b7() { CD D; return new TCRef<int>(D, 1); } // W a constructor template
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'D' ends with its scope, but what a call gives back of it by{{.*}}
void b8() { CD D; [&] { TCLock<CD> Lock(D); }(); } // C a guard in a closure called there
void b9() { TCLock<CD> *p = nullptr; { CD D; p = new TCLock<CD>(D); } (void)p; } // W longer
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
CD g_D;
TCLock<CD> *b10() { return new TCLock<CD>(g_D); } // C a global
