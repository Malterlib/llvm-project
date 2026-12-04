// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 41 (found by the metamorphic gate of the members that never change): what inline assembly is given is an
// operand of its `unknown`, also when it is written in parentheses (its value is the expression's inside them), so a
// view given to it leaves as it does unparenthesized; of every rule.
#include "malterlib-concurrency.h"
inline int g_I;
struct CActorA : CActor
{
	DMibSetInConstructor int mp_Int = 0;
	DMibStaticStorage int *mp_pStatic = &g_I;
	void f_Bare() { asm volatile("" : "=r"(mp_Int)); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:18: warning: 'mp_Int' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:18: warning: 'mp_Int' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	void f_Paren() { asm volatile("" : "=r"((mp_Int))); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:19: warning: 'mp_Int' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:19: warning: 'mp_Int' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	void f_AddressDeref() { asm volatile("" : "=r"((*&mp_Int))); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:26: warning: 'mp_Int' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:26: warning: 'mp_Int' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	void f_Comma() { asm volatile("" : "=r"(((void)0, mp_Int))); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:19: warning: 'mp_Int' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:19: warning: 'mp_Int' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	void f_StaticBare() { asm volatile("" : "=r"(mp_pStatic)); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:24: warning: 'mp_pStatic' is declared to point to what has static storage duration (DMibStaticStorage),{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:24: warning: 'mp_pStatic' is declared to point to what has static storage duration (DMibStaticStorage),{{.*}}
	void f_StaticParen() { asm volatile("" : "=r"((mp_pStatic))); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:25: warning: 'mp_pStatic' is declared to point to what has static storage duration (DMibStaticStorage),{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:25: warning: 'mp_pStatic' is declared to point to what has static storage duration (DMibStaticStorage),{{.*}}
};
