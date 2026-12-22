// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A guard that puts a function object in place for a scope and puts the old one back copies the new one: declared
// DMibKeepsCopyOfArgument it holds a value, and is asked as a keeper itself; declared DMibKeepsArgument, by an lvalue reference, it
// keeps the address. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) { } CFo(DMibKeepsCopyOfArgument CFo const &); CFo(DMibKeepsCopyOfArgument CFo &&); CFo &operator=(DMibKeepsCopyOfArgument CFo const &); void operator()() const; void *m_p; };
template <typename T> struct TCGuardC { template <typename N> TCGuardC(DMibKeepsArgument T &_Value, DMibKeepsCopyOfArgument N &&_New) : m_r(_Value), m_Old(_Value) { m_r = _New; } ~TCGuardC(); T &m_r; T m_Old; };
template <typename T, typename N> TCGuardC(T &, N &&) -> TCGuardC<T>;
struct CCopies { CCopies(DMibKeepsCopyOfArgument CFo const &_f); ~CCopies(); CFo m_f; }; struct CRefers { CRefers(DMibKeepsArgument CFo const &_f); ~CRefers(); CFo const &m_r; };
struct CSet { CSet(); ~CSet(); void f_Copy(DMibKeepsCopyOfArgument CFo const &_f); void f_Refer(DMibKeepsArgument CFo const &_f); CFo m_f; };
struct CState { CFo m_fAdd; int m_n; }; struct CD { int m_V; ~CD(); }; extern CSet g_Set; CSet *fg_Any();
void a1(CState &_S) { int n = 0; auto fAdd = [&] { ++n; }; TCGuardC Set(_S.m_fAdd, fAdd); } // W known false until 7.2.1g: the guard ends before fAdd and n, and restores
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'n' ends with its scope, but a view of it (its address, a re{{.*}}
void a2(CState &_S) { int n = 0; TCGuardC Set(_S.m_fAdd, [&] { ++n; }); } // C the closure written in the call
void a3(CState &_S) { int n = 0; auto fAdd = [&] { ++n; }; TCGuardC Set(_S.m_fAdd, fAdd); fAdd(); } // W known false until 7.2.1g: and called
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'n' ends with its scope, but a view of it (its address, a re{{.*}}
void a4(CState &_S) { int n = 0; auto fAdd = [&] { ++n; }; _S.m_fAdd = fAdd; } // W never put back
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void a5() { CD L; CFo f = [&] { (void)L; }; CCopies g(f); } // W known false until 7.2.1g: a function object copied into a guard that ends first
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a6() { CD L; CFo f = [&] { (void)L; }; CSet s; s.f_Copy(f); } // W known false until 7.2.1g: by a member function
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void w1() { CD L; CFo f = [&] { (void)L; }; CRefers g(f); } // C declared, kept by a local that ends first (R121)
void w2() { CD L; CFo f = [&] { (void)L; }; CSet s; s.f_Refer(f); } // C declared, kept by a local that ends first (R121)
void w3() { CSet s; { CD L; CFo f = [&] { (void)L; }; s.f_Copy(f); } } // W the local that gets the value ends later
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w4() { CD L; CFo f = [&] { (void)L; }; g_Set.f_Copy(f); } // W no local
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w5() { CD L; CFo f = [&] { (void)L; }; fg_Any()->f_Copy(f); } // W anything
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w6(CState &_S) { CCopies *p; { CD L; CFo f = [&] { (void)L; }; p = new CCopies(f); } } // W made by new
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w7() { CD L; CFo f = [&] { (void)L; }; CSet s; s.f_Copy(f); g_Set = s; } // W the local that gets it is copied out
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// The guard as it is written until the declaration is read by every rule: both declarations.
template <typename T> struct TCGuardB { template <typename N> TCGuardB(DMibKeepsArgument T &_Value, DMibKeepsArgument DMibKeepsCopyOfArgument N &&_New) : m_r(_Value), m_Old(_Value) { m_r = _New; } ~TCGuardB(); T &m_r; T m_Old; };
template <typename T, typename N> TCGuardB(T &, N &&) -> TCGuardB<T>; struct CPtrs { int *m_p; char const *m_pStr; };
void b1(CPtrs &_S) { int n = 0; TCGuardB Set(_S.m_p, &n); } // C a pointer to a local
void b2(CPtrs &_S) { int n = 0; new TCGuardB<int *>(_S.m_p, &n); } // W the guard outlives n
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'n' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void b3(CPtrs &_S) { char a[4] = {}; new TCGuardB<char const *>(_S.m_pStr, a); } // C? limit: an array's value is its address, silent as at the pushed head
void b4(CState &_S) { int n = 0; auto fAdd = [&] { ++n; }; new TCGuardB<CFo>(_S.m_fAdd, fAdd); } // W the copy of the closure refers to n
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:89: warning: 'n' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void b5(CPtrs &_S) { char a[4] = {}; TCGuardB Set(_S.m_pStr, a); } // C
void b6(CState &_S) { int n = 0; auto fAdd = [&] { ++n; }; TCGuardB Set(_S.m_fAdd, fAdd); fAdd(); } // C a named closure
// The target it is put into: declared kept (above) it is the guard's until that ends; undeclared, it is a way out (R120).
template <typename T> struct TCGuardU { template <typename N> TCGuardU(T &_Value, DMibKeepsArgument DMibKeepsCopyOfArgument N &&_New) : m_r(_Value), m_Old(_Value) { m_r = _New; } ~TCGuardU() { m_r = m_Old; } T &m_r; T m_Old; };
template <typename T, typename N> TCGuardU(T &, N &&) -> TCGuardU<T>;
void u1(CState &_S) { int n = 0; auto fAdd = [&] { ++n; }; TCGuardU Set(_S.m_fAdd, fAdd); } // W the target is undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
