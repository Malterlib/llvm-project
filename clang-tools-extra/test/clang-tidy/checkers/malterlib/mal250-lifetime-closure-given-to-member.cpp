// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A closure given to a member, a base or an element of a local that keeps it by its declaration (DMibKeepsArgument): it stays in the
// local, unless a destructor written by hand around that part can give it out. Only what it is given to decides, not the closure's form.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
extern bool g_b; struct CD { int m_V = 0; ~CD(); };
struct CFo { CFo(); template <typename t_F> CFo(DMibKeepsArgument t_F const &_f) : m_p(new t_F(_f)) {} CFo(DMibKeepsCopyOfArgument CFo const &); CFo &operator = (DMibKeepsCopyOfArgument CFo const &); ~CFo(); void *m_p; };
struct CK { CFo m_f; CK(); CK(DMibKeepsArgument DMibKeepsCopyOfArgument CFo const &_f); void f_Set(DMibKeepsCopyOfArgument CFo const &_f); void f_SetMoved(DMibKeepsArgument CFo &&_f); void f_SetValue(DMibKeepsArgument CFo _f); template <typename t_F> void f_SetAny(DMibKeepsArgument t_F const &_f) { m_f = CFo(_f); } CK &operator << (DMibKeepsCopyOfArgument CFo const &_f); CK &operator = (DMibKeepsCopyOfArgument CFo const &_f); };
inline CFo g_f;
struct CGives { CK m_K; ~CGives() { g_f = m_K.m_f; } }; struct CUnseen { CK m_K; ~CUnseen(); }; struct CIn { CGives m_G; int m_n; }; struct COut { struct { CK m_K; } m_I; ~COut(); };
struct CElements { CK m_a[2]; ~CElements(); }; struct CDerived : CK { using CK::CK; ~CDerived(); }; struct CBase : CK { virtual ~CBase(); }; struct CMost : CBase { ~CMost(); };
struct CHolds { CK m_K; }; struct CDefaulted { CK m_K; ~CDefaulted() = default; }; struct CBeside { CD m_D; CK m_K; }; struct CPlain : CK { using CK::CK; }; struct COwnDestructor { CFo m_f; ~COwnDestructor(); void f_Set(DMibKeepsCopyOfArgument CFo const &_f); };
#define F [&] { (void)L; }
// by each kind of keep
void a01() { CD L; CGives B; B.m_K.f_Set(F); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope
void a02() { CD L; CGives B; B.m_K.f_SetMoved(F); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope
void a03() { CD L; CGives B; B.m_K.f_SetValue(F); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope
void a04() { CD L; CGives B; B.m_K.f_SetAny(F); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope
void a05() { CD L; CGives B; B.m_K << F; } // W an operator
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope
void a06() { CD L; CGives B; B.m_K = CFo(F); } // W an assignment that keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope
void a07() { CD L; CUnseen B; B.m_K.f_Set(F); } // W a destructor that isn't seen
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope
// each form of the closure
void b01() { CD L; CGives B; B.m_K.f_Set(CFo(F)); } // W in a function object
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope
void b02() { CD L; CGives B; auto c = F; B.m_K.f_Set(c); } // W named
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope
void b03() { CD L; CGives B; CFo c = CFo(F); B.m_K.f_Set(c); } // W a named function object
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope
void b04() { CD L; CGives B; B.m_K.f_Set(CFo{F}); } // W braces
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope
void b05() { CD L; CGives B; B.m_K.f_Set(g_b ? CFo(F) : CFo()); } // W one arm
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope
// each way to the part
void c01() { CD L; CGives B; auto &r = B.m_K; r.f_Set(F); } // W by a reference to it
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope
void c02() { CD L; CGives B; auto *p = &B; p->m_K.f_Set(F); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope
void c03() { CD L; CIn B; B.m_G.m_K.f_Set(F); } // W a class between
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope
void c04() { CD L; COut B; B.m_I.m_K.f_Set(F); } // W the class around that
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope
void c05() { CD L; CElements B; B.m_a[1].f_Set(F); } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope
void c06() { CD L; CDerived B; B.f_Set(F); } // W a base's function, the derived class's destructor
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope
void c07() { CD L; CDerived B(F); } // W a base's constructor, inherited
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope
void c08() { CD L; CMost B; CBase &r = B; r.f_Set(F); } // W by a reference to the base
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope
void c09() { CD L; CGives B; [&] { B.m_K.f_Set(F); }(); } // W in a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope
void c10() { CD L; CGives B; CK *p = &B.m_K; p->f_Set(F); } // W by a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope
void c11() { CD L; CGives B; (&B.m_K)->f_Set(F); } // W its address
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope
// clean
void d01() { CD L; CHolds B; B.m_K.f_Set(F); } // W known false until 7.2.1g: no destructor
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d02() { CD L; CDefaulted B; B.m_K.f_Set(F); } // W known false until 7.2.1g: a defaulted one
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d03() { CD L; CBeside B; B.m_K.f_Set(F); } // W known false until 7.2.1g: that of another member
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d04() { CD L; COwnDestructor B; B.f_Set(F); } // W known false until 7.2.1g: its own function: the declaration answers for its class
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d05() { CD L; CPlain B(F); B.f_Set(F); } // W known false until 7.2.1g: inherited, no destructor
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d06() { CD L; CK B; B.f_Set(F); } // W known false until 7.2.1g: the keeper itself
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d07() { CD L; CK B; CK *p = &B; p->f_Set(F); } // W known false until 7.2.1g: by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
