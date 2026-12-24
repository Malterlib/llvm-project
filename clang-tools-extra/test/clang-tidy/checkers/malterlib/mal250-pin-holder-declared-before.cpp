// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Beside mal250-lifetime-order.cpp: a holder declared BEFORE a local in the same scope is reported when its end reads or runs what
// it holds, that is when its type has a destructor that isn't trivial (a function object, a container, a class that holds one),
// and clean when it is trivially destroyed (7.5.2, R35 and R46).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
struct CFn { CFn(); template <typename tf_F> CFn(DMibKeepsArgument tf_F &&_f) : m_p(new auto(_f)) {} CFn &operator = (CFn &&); ~CFn(); void operator () () const; void *m_p; };
struct CList { CList(); ~CList(); void f_Add(DMibKeepsArgument CD const *_p); CD const **m_pp; };
struct CTrivial { void f_Add(DMibKeepsArgument CD const *_p); CD const *m_p = nullptr; };
struct CHoldsList { CList m_List; };
void f_11() { CD L; CFn f; f = [&] { (void)L; }; f(); } // C [7.5.2] declared after it
void f_12() { CD L; CList List; List.f_Add(&L); } // C [7.5.2]
void f_13() { CTrivial Holder; CD L; Holder.f_Add(&L); } // C [7.5.2] trivially destroyed
void f_14() { CD const *p = nullptr; CD L; p = &L; (void)p->m_V; } // C [7.5.2] a pointer
void f_1() { CFn f; CD L; f = [&] { (void)L; }; f(); } // W [7.5.2] a function object ends after L and holds the closure
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but what refers to it is kept here {{.*}}
void f_2() { CList List; CD L; List.f_Add(&L); } // W [7.5.2] a container
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what refers to it is kept here {{.*}}
void f_3() { CHoldsList Holds; CD L; Holds.m_List.f_Add(&L); } // W [7.5.2] a member of it
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but what refers to it is kept here {{.*}}
