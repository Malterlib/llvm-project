// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 41, the members that never change (CONTRACTS.md §2.1, §2.2; SOLVER.md §9j): the premises PF1 to PF6: what
// can change the member without the body naming it. A placement new over the whole actor, `new (this) CActorP()`, is
// silent in both engines: a stated limit (decision PF1), pinned here.
#include "malterlib-concurrency.h"
inline void *operator new(unsigned long, void *_p) noexcept { return _p; }
extern "C" void *memcpy(void *, void const *, unsigned long);
inline int g_I;
struct CBox { int m_X = 0; };
struct CActorP : CActor
{
	DMibSetInConstructor int m_Set = 0;
	DMibSetInConstructor CBox m_Box;
	int const m_Const = 0;
	CActorP() {}
	void f_P1() { new (this) CActorP(); } // the object made again in place
	void f_P2() { memcpy(&m_Set, &g_I, sizeof(int)); } // memcpy into M
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:16: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:16: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_P3() { memcpy(this, this, sizeof(*this)); } // memcpy into the holder (stated limit)
	void f_P4() { reinterpret_cast<int *>(&m_Box)[0] = 1; } // a reinterpret_cast of M
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:16: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:16: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_P5() { new (&m_Set) int(3); } // placement new over M
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:16: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:16: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_P6() { m_Box.~CBox(); new (&m_Box) CBox(); } // destroyed and made again
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:16: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:31: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:16: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-4]]:31: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_P7() { new (const_cast<int *>(&m_Const)) int(2); } // placement new over a const member
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:16: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspen{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:16: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspen{{.*}}
	void f_P8() { int *p = &m_Set; *p = 4; } // a pointer view in a local, written
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:33: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:33: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_P9() { auto *pThis = this; pThis->m_Set = 5; } // through a local this
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:36: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:36: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_P10(CActorP &_Other) { _Other.m_Set = 6; } // another object
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:32: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:32: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
};
