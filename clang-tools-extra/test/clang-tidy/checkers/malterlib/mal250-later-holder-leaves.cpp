// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A local object that keeps a closure keeps it no longer than itself only while the closure stays in it. What it keeps leaves by
// more than a copy of its own name: a member of it copied or moved out, what a call gives of it by its declaration, another name
// of it (a reference, a pointer, a structured binding) or a call that is given it and what is outside by reference (a swap). What
// is only read, called or copied into a local that ends no later stays; lent to an undeclared parameter it leaves
// (R86). A pointer variable isn't the object it points to. W: reported, C: clean.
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
	explicit operator bool () const;
	void *m_p;
};
struct CVec
{
	void f_Insert(DMibKeepsArgument CFo &&_f);
	DMibReturnsPart() CFo &f_First() { return m_f; }
	int f_GetLen() const;
	void f_Swap(CVec &_Other);
	void f_Append(CVec const &_Other);
	CFo m_f;
	int m_n = 0;
};
struct CHas { CVec m_Vec; int m_n = 0; };
inline CVec g_Vec;
inline CFo g_f;
inline int g_n;
void fg_Exchange2(CVec &, CVec &);
void fg_Fill(CVec &);
void fg_Look(CVec const &);
void fg_LookFo(CFo const &);
void fg_MemberCopied() { CD L; CVec C; C.f_Insert([&] { (void)L; }); g_f = C.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_MemberMoved() { CD L; CVec C; C.f_Insert([&] { (void)L; }); g_Vec.f_Insert(fg_Move(C.m_f)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:84: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void fg_Part() { CD L; CVec C; C.f_Insert([&] { (void)L; }); g_f = C.f_First(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_Reference() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CVec &r = C; g_Vec = r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:88: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void fg_Pointer() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CVec *p = &C; g_Vec = *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:87: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void fg_PointerMember() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CVec *p = &C; g_f = p->m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_Binding() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto &[f, n] = C; g_f = f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_Swapped() { CD L; CVec C; C.f_Insert([&] { (void)L; }); fg_Exchange2(C, g_Vec); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_SwappedMember() { CD L; CVec C; C.f_Insert([&] { (void)L; }); C.f_Swap(g_Vec); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_SwappedIn() { CD L; CVec C; C.f_Insert([&] { (void)L; }); g_Vec.f_Swap(C); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
CFo fg_MemberReturned() { CD L; CVec C; C.f_Insert([&] { (void)L; }); return C.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a param{{.*}}
void fg_InnerClosure() { CD L; CVec C; C.f_Insert([&] { (void)L; }); g_f = [f = C.m_f] { f(); }; } // W: a copy of it in a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void fg_ByReferenceClosure(int _n) { auto f = [&] { (void)_n; }; CVec C; C.f_Insert([&f] { f(); }); g_f = C.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:87: warning: 'f' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_LocalThenOut() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo F = C.m_f; g_f = F; } // W: through a later local
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_Whole() { CD L; CVec C; C.f_Insert([&] { (void)L; }); g_Vec = C; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void fg_ThroughGlobalPointer() { CD L; auto *p = &g_Vec; p->f_Insert([&] { (void)L; }); } // W: the pointer variable isn't the holder
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_ThroughParameter(CVec *_p) { CD L; auto *p = _p; p->f_Insert([&] { (void)L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:71: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_Reseated() { CD L; CVec C; CVec *p = &C; p = &g_Vec; p->f_Insert([&] { (void)L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void fg_Stays() { CD L; CVec C; C.f_Insert([&] { (void)L; }); C.m_f(); g_n = C.m_n + C.f_GetLen(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_CalledThroughPart() { CD L; CVec C; C.f_Insert([&] { (void)L; }); if (C.f_First()) C.f_First()(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_ReferenceStays() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CVec &r = C; r.m_f(); fg_Look(r); } // W undeclared, what C holds can leave (7.5.3a, 7.5.3c): to const, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_PointerToLocal() { CD L; CVec C; CVec *p = &C; p->f_Insert([&] { (void)L; }); } // W known false until 7.2.1g: what it points to is the later local
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_LocalCopy() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CFo F = C.m_f; F(); } // W known false until 7.2.1g: the copy ends first
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_SwappedLocal() { CD L; CVec C; C.f_Insert([&] { (void)L; }); CVec D; fg_Exchange2(C, D); C.f_Swap(D); } // W undeclared, what C holds can leave (7.5.3a, 7.5.3c): both end before L, but fg_Exchange2 isn't declared a swap
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_Lent() { CD L; CVec C; C.f_Insert([&] { (void)L; }); fg_Look(C); fg_LookFo(C.m_f); g_Vec.f_Append(C); } // W undeclared, what C holds can leave (7.5.3a, 7.5.3c): to references to const, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_Filled() { CD L; CVec C; C.f_Insert([&] { (void)L; }); fg_Fill(C); } // W undeclared, what C holds can leave (7.5.3a, 7.5.3c): a changeable reference, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void fg_MemberHolder() { CD L; CHas H; H.m_Vec.f_Insert([&] { (void)L; }); g_n = H.m_n; } // W known false until 7.2.1g: a member of the later local
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void fg_MemberHolderOut() { CD L; CHas H; H.m_Vec.f_Insert([&] { (void)L; }); g_Vec = H.m_Vec; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:87: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void fg_CapturedStays() { CD L; CVec C; C.f_Insert([&] { (void)L; }); auto f = [&] { C.m_f(); }; f(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
