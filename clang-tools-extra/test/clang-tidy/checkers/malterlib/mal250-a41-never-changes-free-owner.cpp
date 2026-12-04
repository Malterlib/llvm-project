// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 41, the members that never change (SOLVER.md §9j): a declared owner given to a free function with a const
// twin by reference (A4), as the real TCVector is iterated (a free begin and end), reads; written through what it
// gives, it changes. The IR gives a reference parameter the object's address: the twin is asked of either form (found
// by the real-header gate on the real SQLite backend).
#include "malterlib-actor-phase.h"
inline int g_I;
struct CActorR : NMib::NConcurrency::CActor
{
	DMibSetInConstructor NMib::NContainer::TCVector<int> m_V;
	void f_Read() { for (auto const &x : m_V) g_I += x; } // C
	void f_ReadRef() { for (auto &x : m_V) g_I += x; } // C
	void f_Write() { for (auto &x : m_V) x = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:39: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:39: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_Begin() { g_I += *begin(m_V); } // C
	void f_BeginWrite() { *begin(m_V) = 2; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:24: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:24: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
};
