// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 44 item 2: a generic lambda called in place is lowered as the specialization its call names; a member
// that never changes named only through a DEPENDENT expression of it (`x.m_Set` with `x` of a deduced type) is named
// in the specialization's body, not in the pattern the lambda expression holds. The sixth rule's scoping (which roots
// can hold one of its sinks) walks the specialization too, and so does the accounting's plain second finder. Marks:
// // W wrong, // C correct code. In a constructor the lambda's change is a change while constructing (the old engine
// judges a generic lambda as a function of its own and reports it).
#include "malterlib-actor-phase.h"
inline int g_I;
template <typename T> void fg_Set(T &x) { x = 1; }
struct CActorG : CActor
{
	DMibSetInConstructor int m_Set = 0;
	int const m_Const = 0;
	void f_DepWrite() { [&](auto &x) { x.m_Set = 1; }(*this); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:37: warning: 'm_Set' is declared to change only while its object is made {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:37: warning: 'm_Set' is declared to change only while its object is made {{.*}}
	void f_DepRead() { [&](auto &x) { g_I = x.m_Set; }(*this); } // C
	void f_DepPtrWrite() { [&](auto *p) { p->m_Set = 2; }(this); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:40: warning: 'm_Set' is declared to change only while its object is made {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:40: warning: 'm_Set' is declared to change only while its object is made {{.*}}
	void f_DepThisWrite() { [&](auto) { this->m_Set = 3; }(0); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:38: warning: 'm_Set' is declared to change only while its object is made {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:38: warning: 'm_Set' is declared to change only while its object is made {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:38: warning: 'm_Set' is declared to change only while its object is made {{.*}}
	void f_DepCall() { [&](auto &x) { fg_Set(x.m_Set); }(*this); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:36: warning: 'm_Set' is declared to change only while its object is made {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:36: warning: 'm_Set' is declared to change only while its object is made {{.*}}
	void f_DepTwice() { auto L = [&](auto &x) { x.m_Set = 1; }; L(*this); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:46: warning: 'm_Set' is declared to change only while its object is made {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:46: warning: 'm_Set' is declared to change only while its object is made {{.*}}
	void f_DepCast() { [&](auto &x) { const_cast<int &>(x.m_Const) = 1; }(*this); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:36: warning: 'm_Const' is const, which coroutines rely on to keep what th{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:36: warning: 'm_Const' is const, which coroutines rely on to keep what th{{.*}}
	void f_DepCastRead() { [&](auto &x) { g_I = x.m_Const; }(*this); } // C
	void f_DepNested() { [&](auto &x) { [&] { x.m_Set = 4; }(); }(*this); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:44: warning: 'm_Set' is declared to change only while its object is made {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:44: warning: 'm_Set' is declared to change only while its object is made {{.*}}
	void f_DepExplicit() { [&]<typename T>(T &x) { x.m_Set = 5; }.template operator()<CActorG>(*this); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:49: warning: 'm_Set' is declared to change only while its object is made {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:49: warning: 'm_Set' is declared to change only while its object is made {{.*}}
	void f_DepPack() { [&](auto &...x) { ((x.m_Set = 6), ...); }(*this); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:41: warning: 'm_Set' is declared to change only while its object is made {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:41: warning: 'm_Set' is declared to change only while its object is made {{.*}}
	CActorG() { [&](auto &x) { x.m_Set = 7; }(*this); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:29: warning: 'm_Set' is declared to change only while its object is made {{.*}}
	// A const member written through a cast in its own constructor: both engines are silent when it is written
	// there directly or in a lambda that isn't generic (a shared limit); the old engine reports the generic lambda's
	// only because it judges it as a function of its own.
	CActorG(int) { [&](auto &x) { const_cast<int &>(x.m_Const) = 1; }(*this); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:32: warning: 'm_Const' is const, which coroutines rely on to keep what th{{.*}}
	CActorG(char) { [&] { const_cast<int &>(m_Const) = 1; }(); } // W
};
