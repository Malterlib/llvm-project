// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a later local keeps leaves also through the parameter of a closure of the function that is given it (by reference, by
// pointer, to const, generic, through a second closure: a parameter is another name of what the call gives), through an array of
// pointers (what an element points to isn't in the array), through a const member function that is given something outside to
// write into, and through a call of a function pointer, whose result can be anything it was given (R62). A parameter to const is
// trusted: it is checked in the function, also through a pointer (R66 Q3). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; };
struct CFo
{
	CFo();
	template <typename tf_F> CFo(DMibKeepsArgument tf_F &&_f) : m_p(new auto(_f)) {}
	CFo(CFo const &);
	CFo(CFo &&);
	CFo &operator = (CFo const &);
	~CFo();
	void operator () () const;
	void *m_p;
};
struct CVec
{
	void f_Insert(DMibKeepsArgument CFo &&_f);
	void f_CopyTo(CVec &_o) const;
	void f_CopyTo2(CFo *_o) const;
	int f_Count(int &o_n) const;
	CFo &f_Undeclared();
	CFo m_f;
};
struct CPointers { CFo *m_ap[2]; };
inline CVec g_Vec;
inline CFo g_f;
void fg_Swap2(CVec &, CVec &);
void fg_SwapF(CFo &, CFo &);
void fg_FromConst(CVec const &_v, CVec &_o);
CFo &fg_Undeclared(CVec &_v);
CFo fg_UndeclaredConst(CVec const &_v);
// A closure's parameter.
void fg_Called() { CD L; CVec C; C.f_Insert([&] { (void)L; }); [](CVec &x) { g_f = x.m_f; }(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_Named() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [](CVec &x) { g_Vec = x; }; l(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_Pointer() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [](CVec *x) { g_f = x->m_f; }; l(&C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_ToConst() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [](CVec const &x) { g_f = x.m_f; }; l(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_Generic() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [&](auto &x) { g_f = x.m_f; }; l(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_Second() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [](auto &&f, CVec &x) { f(x); }; l([](CVec &y) { g_Vec = y; }, C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_Member() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [](CFo &x) { g_f = x; }; l(C.m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_ParameterStays() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [&](CVec &x) { x.m_f(); }; l(C); } // C
void fg_MemberStays() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [&](CFo &x) { x(); }; l(C.m_f); } // C
void fg_ParameterCopied() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [&](CFo x) { x(); }; l(C.m_f); } // C: the closure's own copy
// Arrays of pointers.
void fg_StoredThrough() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo *Out[1] = {&g_f}; *Out[0] = C.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_StoredThroughMember() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CPointers P{{&g_f, &g_f}}; *P.m_ap[0] = C.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_SwappedThrough() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CVec *T[1] = {&g_Vec}; fg_Swap2(C, *T[0]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_SwappedMemberThrough() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo *T[1] = {&g_f}; fg_SwapF(C.m_f, *T[0]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_InsertedThrough() { CD L; CVec *T[1] = {&g_Vec}; T[0]->f_Insert([&] { (void)L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_InsertedThroughBoth() { CD L; CVec *T[2][2] = {{&g_Vec, &g_Vec}, {&g_Vec, &g_Vec}}; T[1][0]->f_Insert([&] { (void)L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:112: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_ArrayOfObjects() { CD L; CVec A[2]; A[1].f_Insert([&] { (void)L; }); (*A).f_Insert([&] { (void)L; }); (&A[0])->f_Insert([&] { (void)L; }); } // C
// Const member functions.
void fg_CopiedTo() { CD L; CVec C; C.f_Insert([&] { (void)L; }); C.f_CopyTo(g_Vec); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_CopiedToPointer() { CD L; CVec C; C.f_Insert([&] { (void)L; }); C.f_CopyTo2(&g_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_CopiedToLocal() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CVec D; C.f_CopyTo(D); } // C
void fg_Counted(int &o_n) { CD L; CVec C; C.f_Insert([&] { (void)L; }); (void)C.f_Count(o_n); } // C: a number can't hold it
void fg_LentToConst() { CD L; CVec C; C.f_Insert([&] { (void)L; }); fg_FromConst(C, g_Vec); } // C: the callee is checked
// A function pointer.
void fg_ThroughFunctionPointer() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo &(*pf)(CVec &) = &fg_Undeclared; g_f = pf(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_ThroughFunctionPointerRead() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo &(*pf)(CVec &) = &fg_Undeclared; pf(C)(); } // C
void fg_ThroughFunctionPointerConst() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo (*pf)(CVec const &) = &fg_UndeclaredConst; g_f = pf(C); } // C: a parameter to const is trusted
void fg_ThroughMemberPointer() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo &(CVec::*pm)() = &CVec::f_Undeclared; g_f = (C.*pm)(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_ThroughMemberPointerRead() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo &(CVec::*pm)() = &CVec::f_Undeclared; (C.*pm)()(); } // C
