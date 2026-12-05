// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Fix list 18 item 3 (reviews/audit-sixth-4 fA2): an `operator ->` of the handle that gives an arrow proxy by value
// (a class that isn't the handle's own) makes the handle not followed: its making is reported. Before, the arrow was
// trusted and only a pointer result was followed, so what the proxy gives was never judged. Marks: // W wrong, // C
// correct code.
#include "malterlib-actor-phase.h"
namespace NMib::NContainer
{
	template <typename T> struct TCArrow { T *m_p; T *operator -> () const; };
	template <typename T>
	struct TCSet
	{
		struct CIteratorConst { T const &operator * () const; CIteratorConst &operator ++ (); explicit operator bool () const; };
		struct CIterator
		{
			TCArrow<T> operator -> () const; // an arrow proxy by value
			CIterator &operator ++ ();
			explicit operator bool () const;
		};
		CIterator begin();
		CIterator end();
		CIteratorConst begin() const;
		CIteratorConst end() const;
	};
}
using namespace NMib::NContainer;
struct CVal { int m_X; void f_Set(int); };
inline CVal *g_pVal;
struct CActorP : CActor
{
	DMibSetInConstructor TCSet<CVal> m_SV;
	void f_Write() { auto It = m_SV.begin(); It->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:43: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:29: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_Call() { auto It = m_SV.begin(); It->f_Set(1); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:42: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:28: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_Temp() { m_SV.begin()->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:18: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:18: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_Loop() { for (auto It = m_SV.begin(); It; ++It) It->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:57: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:33: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_Kept() { auto It = m_SV.begin(); g_pVal = It.operator->().m_p; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:51: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:28: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_Local() { auto It = m_SV.begin(); auto A = It.operator->(); A->m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:69: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:29: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	int f_Read() { auto It = m_SV.begin(); return It ? 1 : 0; } // C (only tested)
	int f_ReadArrow() { auto It = m_SV.begin(); return It->m_X; } // C (reported at the making: `->` gives a proxy by value)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:32: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	CActorP() { auto It = m_SV.begin(); g_pVal = It.operator->().operator->(); } // W (leaves the constructor)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:38: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:24: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
};
