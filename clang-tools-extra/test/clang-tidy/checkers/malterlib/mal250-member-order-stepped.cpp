// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A pointer that is stepped, indexed or offset inside a member and then written through is still into that member (7.5.4a).
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CObj { int m_n = 0; }; struct CEn { ~CEn(); CObj const *m_p = nullptr; }; extern int g_n; using FF = NMib::NFunction::TCFunction<void ()>; void fg_N() noexcept;
template <typename t> struct DMibEntryContainer(t) TCDec { ~TCDec(); void f_Add(DMibKeepsArgument t const &_v); DMibReturnsPart() t &f_Insert(); DMibReturnsPart() t &operator [] (int); DMibReturnsPart() t *begin(); t *m_p; };
struct CGr { CGr(); template <typename F> CGr(DMibKeepsArgument F &&_f) : m_p(nullptr) {} CGr(CGr &&); ~CGr(); void *m_p; };
struct s01 { TCDec<CEn> m_V; CObj m_O; void f() { CEn *p = &m_V[0]; ++p; p->m_p = &m_O; } }; // W stepped, members
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'm_O' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
struct s02 { TCDec<CEn> m_V; CObj m_O; void f() { CEn *p = &m_V[0]; p->m_p = &m_O; } }; // W not stepped
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_O' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
struct s03 { TCDec<CEn> m_V; CObj m_O; void f() { CEn *p = &m_V[0]; p[1].m_p = &m_O; } }; // W indexed
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_O' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
struct s04 { TCDec<CEn> m_V; CObj m_O; void f() { (&m_V[0] + 1)->m_p = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_O' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
struct s05 { CEn m_a[4]; CObj m_O; void f() { CEn *p = m_a; ++p; p->m_p = &m_O; } }; // W an array
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'm_O' ends before 'm_a' when their object is destroyed, since it is made after it,{{.*}}
struct s06 { CObj m_O; TCDec<CEn> m_V; void f() { CEn *p = &m_V[0]; ++p; p->m_p = &m_O; } }; // C declared after
struct CPl { CObj const *m_p = nullptr; };
struct s07 { TCDec<CEn> m_V; CObj m_O; TCDec<CEn> m_W; void f() { CEn *p = &m_V[0]; ++p; p->m_p = &m_O; } }; // W with one after that could have it too
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_O' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
struct s08 { TCDec<CEn> m_V; TCDec<CEn> m_W; CObj m_O; void f() { CEn *p = &m_W[0]; ++p; p->m_p = &m_O; } }; // W two, both before
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_O' ends before 'm_W' when their object is destroyed, since it is made after it,{{.*}}
struct s09 { TCDec<CPl> m_V; CObj m_O; void f() { CPl *p = &m_V[0]; ++p; p->m_p = &m_O; } }; // C nothing reads it
struct s10 { TCDec<CEn> m_V; CObj m_O; void f() { CEn *p = &m_V[0]; ++p; p->m_p = &m_O; p->m_p = nullptr; } }; // C, reported: a known false report (R394): a view taken out again by the same stepped pointer
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'm_O' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
struct s11 { TCDec<CEn> m_V; CObj m_O; void f() { CEn *p = &m_V[0]; ++p; p->m_p = &m_O; ++p; p->m_p = nullptr; } }; // W another one
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'm_O' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
struct CB1 { TCDec<CEn> m_V; }; struct s12 : CB1 { CObj m_O; void f() { CEn *p = &m_V[0]; ++p; p->m_p = &m_O; } }; // W in a base
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'm_O' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
struct s13 { int m_a[4]; TCDec<CEn> m_V; CObj m_O; void f() { int *q = m_a; ++q; CEn *p = &m_V[0]; p += 2; p->m_p = &m_O; } }; // W += and a number beside
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'm_O' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
struct s14 { struct CI { TCDec<CEn> m_V; } m_I; CObj m_O; void f() { CEn *p = &m_I.m_V[0]; ++p; p->m_p = &m_O; } }; // W deeper
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'm_O' ends before 'm_I' when their object is destroyed, since it is made after it,{{.*}}
struct s15 { CObj m_O; TCDec<CEn> m_V; CObj m_Q; void f() { CEn *p = &m_V[0]; ++p; p->m_p = &m_O; } }; // C
struct s16 { CEn *m_pR; CObj m_O; void f() { CEn *p = m_pR; ++p; p->m_p = &m_O; } }; // C not its own
struct s17 { TCDec<CEn> m_V; CObj m_O; void f(CEn *_p) { ++_p; _p->m_p = &m_O; } }; // ? a parameter
struct s18 { TCDec<CEn> m_V; CObj m_O; void f() { for (CEn *p = &m_V[0]; p != &m_V[0] + 3; ++p) p->m_p = &m_O; } }; // W a loop
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'm_O' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
