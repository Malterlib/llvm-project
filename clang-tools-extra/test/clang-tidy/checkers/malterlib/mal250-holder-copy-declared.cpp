// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A written copy, move or assignment declared to keep only a copy of what it is given (DMibKeepsCopyOfArgument) copies then and
// there: before the holder is given anything it takes nothing. Without the declaration it can keep the address. W: reported, C: clean.
// (Given converted, as here, a closure is reported in any case until 7.2.1g, R248 (a).)
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) { } CFo(DMibKeepsCopyOfArgument CFo const &); CFo(DMibKeepsCopyOfArgument CFo &&); CFo &operator=(DMibKeepsCopyOfArgument CFo const &); void operator()() const; void *m_p; };
struct CDec { CDec(); CDec(DMibKeepsCopyOfArgument CDec const &); CDec(DMibKeepsCopyOfArgument CDec &&); CDec &operator=(DMibKeepsCopyOfArgument CDec const &); CDec &operator=(DMibKeepsCopyOfArgument CDec &&); CFo m_f; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CUnd { CUnd(); CUnd(CUnd const &); CUnd(CUnd &&); CUnd &operator=(CUnd const &); CUnd &operator=(CUnd &&); CFo m_f; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CPart { CPart(); CPart(DMibKeepsCopyOfArgument CPart const &); CPart &operator=(CPart const &); CFo m_f; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CProm { CProm(); CProm(DMibSharesStateWithArgument CProm const &); CProm &operator=(DMibSharesStateWithArgument CProm const &); void *m_p; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CBoth { CBoth(); CBoth(DMibKeepsCopyOfArgument CBoth const &); CBoth &operator=(DMibKeepsCopyOfArgument CBoth const &); CProm m_p; void f_Insert(DMibKeepsArgument CFo &&_f); };
template <typename T> struct TCCont { TCCont(); TCCont(DMibKeepsCopyOfArgument TCCont const &); TCCont &operator=(DMibKeepsCopyOfArgument TCCont const &); void *m_pData; void f_Insert(DMibKeepsArgument CFo &&_f); };
extern CProm g_Prom; extern CBoth g_Both; extern TCCont<CProm> g_ContP; extern TCCont<CFo> g_ContF;
struct CIn { CDec m_c; void f_Insert(DMibKeepsArgument CFo &&_f); }; struct CInU { CUnd m_c; void f_Insert(DMibKeepsArgument CFo &&_f); };
extern CDec g_Dec; extern CUnd g_Und; extern CPart g_Part; extern CIn g_In; extern CInU g_InU; extern bool g_b; struct CD { int m_V; ~CD(); };
#define INS C.f_Insert([&] { (void)L; })
void c1() { CD L; CDec C; g_Dec = C; INS; } // W known false until 7.2.1g: declared
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c2() { CD L; CDec C; g_Dec = static_cast<CDec &&>(C); INS; } // W known false until 7.2.1g: moved, declared
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
CDec c3() { CD L; CDec C; if (g_b) return C; INS; return CDec(); } // W known false until 7.2.1g: returned before
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c4() { CD L; CIn C; g_In = C; INS; } // W known false until 7.2.1g: by the compiler, of a member whose copy is declared
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
CIn c5() { CD L; CIn C; if (g_b) return C; INS; return CIn(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
CPart c6() { CD L; CPart C; if (g_b) return C; INS; return CPart(); } // W known false until 7.2.1g: the constructor is declared
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w1() { CD L; CUnd C; g_Und = C; INS; } // W undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w2() { CD L; CUnd C; g_Und = static_cast<CUnd &&>(C); INS; } // W undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
CUnd w3() { CD L; CUnd C; if (g_b) return C; INS; return CUnd(); } // W undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w4() { CD L; CInU C; g_InU = C; INS; } // W by the compiler, of a member whose copy is written and undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w5() { CD L; CPart C; g_Part = C; INS; } // W the assignment isn't declared
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w6() { CD L; CDec C; INS; g_Dec = C; } // W after it
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
CDec w7() { CD L; CDec C; INS; return C; } // W after it
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c7() { CD L; TCCont<CFo> C; g_ContF = C; INS; } // W known false until 7.2.1g: a container of closures, declared
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w9() { CD L; TCCont<CProm> C; g_ContP = C; INS; } // W of what shares its state
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w10() { CD L; CProm C; g_Prom = C; INS; } // W declared to share
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w11() { CD L; CBoth C; g_Both = C; INS; } // W a member's copy is
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w8() { CD L; CDec C; for (int i = 0; i < 2; ++i) { g_Dec = C; INS; } } // W the next round
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
