// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 41, the members that never change (CONTRACTS.md §2.1, §2.2; SOLVER.md §9j): const-removing casts of const
// members and of members declared DMibSetInConstructor (decision D1).
#include "malterlib-concurrency.h"
inline int g_I;
template <typename T> T const &fg_AsConstBody(T &_t) { return _t; }
template <typename T> T const &fg_AsConstDecl(T &_t);
int const &fg_AsConstInt(int &_t);
void fg_ChangeInt(int &_t);
struct CActorD : CActor
{
	DMibSetInConstructor int m_Set = 0;
	int const m_Const = 0;
	CActorD() {}
	void f_1() { g_I = fg_AsConstBody(m_Set); } // given by non-const reference, a template with a body
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:21: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:21: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_2() { g_I = fg_AsConstDecl(m_Set); } // a template without body
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:21: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:21: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_3() { g_I = fg_AsConstInt(m_Set); } // a plain function
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:21: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:21: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_4() { fg_ChangeInt(m_Set); } // void result
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:15: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:15: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_5() { const_cast<int &>(fg_AsConstInt(m_Set)) = 2; }
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:33: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:33: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_6() const { const_cast<int &>(m_Const) = 2; } // a const member in a const function
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:21: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspen{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:21: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspen{{.*}}
	void f_7() const { const_cast<int &>(m_Set) = 2; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:21: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_8() { const_cast<int &>(m_Set) = 2; } // a non-const function: the cast removes nothing
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:15: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:15: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
};
