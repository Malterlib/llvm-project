// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DEF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor', malterlib-actor-phase.DebugExclusions: list}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --check-prefix=ACC --implicit-check-not=exclusion-unaccounted

// Fix list 18 item 1 (reviews/audit-sixth-4 fB1): a lambda with a static call operator (C++23) called in place is
// inlined where it is called, as one with an implicit object is: its parameters are given the call's arguments (it has
// no object, and captures nothing). The root finder takes it as called in place, so it is no root of its own: before,
// the call was lowered as an opaque call and its body was analysed nowhere. Fix list 18 item 2: the accounting (ACC)
// fails on a lambda the root finder takes as called in place that a root's lowering reaches and doesn't inline; a
// lambda in a variable template specialization's constant initializer is one the compiler evaluates (not lowered
// where it is written), as in a variable's. Marks: // W wrong, // C correct code.
// ACC: exclusion-accounting definitions {{[0-9]+}} unaccounted 0
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
void fg_Need(DMibStaticStorage CD *_p);
CD *fg_Unknown();
CD g_D;
struct CActorS;
inline CActorS *g_pActorS;
struct CActorS : CActor
{
	DMibSetInConstructor int m_Set = 0;
	void f_Generic() { [](auto &x) static { x.m_Set = 1; }(*this); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:42: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:42: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:42: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_Plain() { [](CActorS &x) static { x.m_Set = 1; }(*this); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:43: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:43: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:43: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_Global() { []() static { g_pActorS->m_Set = 1; }(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:34: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:34: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:34: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_Nested() { [](CActorS &x) static { [&] { x.m_Set = 1; }(); }(*this); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:50: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:50: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:50: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_Named() { auto L = [](auto &x) static { x.m_Set = 1; }; L(*this); } // W (a root of its own)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:49: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:49: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:49: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_Member() { []() static { g_pActorS->m_Set = 1; }.operator()(); } // W (a root of its own)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:34: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:34: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:34: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	int f_Read() { return [](CActorS &x) static { return x.m_Set; }(*this); } // C
	CActorS()
	{
		[](CActorS &x) static { x.m_Set = 1; }(*this); // C a change while constructing (the old engine: another object)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:27: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:27: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
		[](auto &x) static { x.m_Set = 2; }(*this); // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:24: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-2]]:24: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	}
};
void fg_Free(CActorS &a) { [](auto &x) static { x.m_Set = 1; }(a); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:49: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:49: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:49: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
void f1() { []() static { fg_Need(fg_Unknown()); }(); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:35: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:35: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:35: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
void f2() { [](auto) static { fg_Need(fg_Unknown()); }(0); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:39: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:39: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:39: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
void f3() { [](CD *p) static { fg_Need(p); }(fg_Unknown()); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:40: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:40: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
// CHECK-MESSAGES-DEF: :[[@LINE-3]]:40: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
void f4() { [](CD *p) static { fg_Need(p); }(&g_D); } // C (a parameter given only static data; the old engine: a parameter)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:40: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
void f5() { []() static { fg_Need(&g_D); }(); } // C
void f6() { [](auto *p) static { fg_Need(p); }(&g_D); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:42: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
template <class T> int t_Constant = []() { [[assume(true)]]; return 0; }(); // C
inline int g_UseConstant = t_Constant<int>;
