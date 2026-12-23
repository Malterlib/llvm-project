// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// What a later local keeps leaves also through the parameter of a closure of the function that is given it (by reference, by
// pointer, to const, generic, through a second closure: a parameter is another name of what the call gives), through an array of
// pointers (what an element points to isn't in the array), through a const member function that is given something outside to
// write into, and through a call of a function pointer, whatever is done with its result (R62, DEFINITION-2 7.5.3a). To a
// parameter to const too: what it holds can be copied out (R86). W: reported, C: clean.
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
void fg_Look(int);
void fg_SwapF(CFo &, CFo &);
void fg_FromConst(CVec const &_v, CVec &_o);
CFo &fg_Undeclared(CVec &_v);
CFo fg_UndeclaredConst(CVec const &_v);
void fg_Leak(CVec &_v);
void fg_LeakPointer(CVec *_p);
void fg_LeakMember(CFo &_f);
// A closure's parameter.
void fg_Called() { CD L; CVec C; C.f_Insert([&] { (void)L; }); [](CVec &x) { g_f = x.m_f; }(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_Named() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [](CVec &x) { g_Vec = x; }; l(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:94: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); k{{.*}}
void fg_Pointer() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [](CVec *x) { g_f = x->m_f; }; l(&C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_ToConst() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [](CVec const &x) { g_f = x.m_f; }; l(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_Generic() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [&](auto &x) { g_f = x.m_f; }; l(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_Second() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [](auto &&f, CVec &x) { f(x); }; l([](CVec &y) { g_Vec = y; }, C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:130: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); k{{.*}}
void fg_Member() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [](CFo &x) { g_f = x; }; l(C.m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_ParameterStays() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [&](CVec &x) { x.m_f(); }; l(C); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_MemberStays() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [&](CFo &x) { x(); }; l(C.m_f); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_ParameterCopied() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto l = [&](CFo x) { x(); }; l(C.m_f); } // W known false until 7.2.1g: the closure's own copy
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// Arrays of pointers.
void fg_StoredThrough() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo *Out[1] = {&g_f}; *Out[0] = C.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_StoredThroughMember() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CPointers P{{&g_f, &g_f}}; *P.m_ap[0] = C.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_SwappedThrough() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CVec *T[1] = {&g_Vec}; fg_Swap2(C, *T[0]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_SwappedMemberThrough() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo *T[1] = {&g_f}; fg_SwapF(C.m_f, *T[0]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_InsertedThrough() { CD L; CVec *T[1] = {&g_Vec}; T[0]->f_Insert([&] { (void)L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_InsertedThroughBoth() { CD L; CVec *T[2][2] = {{&g_Vec, &g_Vec}, {&g_Vec, &g_Vec}}; T[1][0]->f_Insert([&] { (void)L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:112: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_ArrayOfObjects() { CD L; CVec A[2]; A[1].f_Insert([&] { (void)L; }); (*A).f_Insert([&] { (void)L; }); (&A[0])->f_Insert([&] { (void)L; }); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:93: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:130: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// Const member functions.
void fg_CopiedTo() { CD L; CVec C; C.f_Insert([&] { (void)L; }); C.f_CopyTo(g_Vec); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_CopiedToPointer() { CD L; CVec C; C.f_Insert([&] { (void)L; }); C.f_CopyTo2(&g_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_CopiedToLocal() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CVec D; C.f_CopyTo(D); } // W the other local gets its address
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_Counted(int &o_n) { CD L; CVec C; C.f_Insert([&] { (void)L; }); (void)C.f_Count(o_n); } // W known false until 7.2.1g: a number can't hold it
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_LentToConst() { CD L; CVec C; C.f_Insert([&] { (void)L; }); fg_FromConst(C, g_Vec); } // W: it can copy what C holds into the other (R86)
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// A function pointer.
void fg_ThroughFunctionPointer() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo &(*pf)(CVec &) = &fg_Undeclared; g_f = pf(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_ThroughFunctionPointerRead() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo &(*pf)(CVec &) = &fg_Undeclared; pf(C)(); } // W: it leaves by being given, whatever is done with the result (7.5.3a)
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_ThroughFunctionPointerConst() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo (*pf)(CVec const &) = &fg_UndeclaredConst; g_f = pf(C); } // W: to const too, what it holds can be copied out (R86)
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_ThroughFunctionPointerVoid() { CD L; CVec C; C.f_Insert([&] { (void)L; }); void (*pf)(CVec &) = &fg_Leak; pf(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_ThroughFunctionPointerAddress() { CD L; CVec C; C.f_Insert([&] { (void)L; }); void (*pf)(CVec *) = &fg_LeakPointer; pf(&C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_ThroughFunctionPointerMember() { CD L; CVec C; C.f_Insert([&] { (void)L; }); void (*pf)(CFo &) = &fg_LeakMember; pf(C.m_f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_ThroughMemberPointer() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo &(CVec::*pm)() = &CVec::f_Undeclared; g_f = (C.*pm)(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_ThroughMemberPointerRead() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo &(CVec::*pm)() = &CVec::f_Undeclared; (C.*pm)()(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// What left before the closure was given to the holder wasn't the closure.
void fg_SwappedBefore() { CD L; CVec C; fg_Swap2(C, g_Vec); C.f_Insert([&] { (void)L; }); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_SwappedBeforeAndAfter() { CD L; CVec C; fg_Swap2(C, g_Vec); C.f_Insert([&] { (void)L; }); fg_Swap2(C, g_Vec); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_SwappedBeforeInLoop() { CD L; CVec C; for (int i = 0; i < 2; ++i) { fg_Swap2(C, g_Vec); C.f_Insert([&] { (void)L; }); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_SwappedBeforeEachRound() { CD L; for (int i = 0; i < 2; ++i) { CVec C; fg_Swap2(C, g_Vec); C.f_Insert([&] { (void)L; }); } } // W known false until 7.2.1g: a new holder each round
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_NamedBefore() { CD L; CVec C; CVec &r = C; C.f_Insert([&] { (void)L; }); g_Vec = r; } // W: the other name is used after
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:90: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void fg_OtherBranch(bool _b) { CD L; CVec C; if (_b) fg_Swap2(C, g_Vec); else C.f_Insert([&] { (void)L; }); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_NamedClosureBefore() { CD L; auto f = [&] { (void)L; }; CVec C; fg_Swap2(C, g_Vec); C.f_Insert(f); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_SwitchFallsInto(int _n) { CD L; CVec C; switch (_n) { case 0: C.f_Insert([&] { (void)L; }); case 1: fg_Swap2(C, g_Vec); break; default: break; } } // W: falls into it
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_SwitchOtherCase(int _n) { CD L; CVec C; switch (_n) { case 0: fg_Swap2(C, g_Vec); break; case 1: C.f_Insert([&] { (void)L; }); break; } } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_DoWhile(int _n) { CD L; CVec C; do { fg_Swap2(C, g_Vec); C.f_Insert([&] { (void)L; }); } while (--_n > 0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_DoWhileOnce() { CD L; CVec C; do { fg_Swap2(C, g_Vec); C.f_Insert([&] { (void)L; }); } while (false); } // W known false until 7.2.1g: one round
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_GivenInHandler() { CD L; CVec C; try { fg_Swap2(C, g_Vec); } catch (int) { C.f_Insert([&] { (void)L; }); } } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_GivenInHandlerAgain(int _n) { CD L; CVec C; while (_n-- > 0) { try { fg_Swap2(C, g_Vec); } catch (int) { C.f_Insert([&] { (void)L; }); } } } // W: the next round
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_GivenInTry() { CD L; CVec C; try { C.f_Insert([&] { (void)L; }); fg_Look(1); } catch (int) { fg_Swap2(C, g_Vec); } } // W: thrown after it was given
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_JumpBack(int _n) { CD L; CVec C; Again: fg_Swap2(C, g_Vec); C.f_Insert([&] { (void)L; }); if (--_n > 0) goto Again; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_JumpForward(int _n) { CD L; CVec C; fg_Swap2(C, g_Vec); if (_n) goto Done; C.f_Insert([&] { (void)L; }); Done: C.m_f(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_SwappedInClosureBefore() { CD L; CVec C; auto f = [&] { fg_Swap2(C, g_Vec); }; C.f_Insert([&] { (void)L; }); f(); } // W: called after
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}

// A parameter by value of the function itself ends after every local of the body.
void fg_IntoParameter(CVec _C) { CD L; CVec D; D.f_Insert([&] { (void)L; }); _C = D; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: 'L' ends with its scope, but what refers to it is kept here in '_C', which is declared in a scope enclosing 'L''s and can{{.*}}
void fg_MemberIntoParameter(CFo _f) { CD L; CVec D; D.f_Insert([&] { (void)L; }); _f = D.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
