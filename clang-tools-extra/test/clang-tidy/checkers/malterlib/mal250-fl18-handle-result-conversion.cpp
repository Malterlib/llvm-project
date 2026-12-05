// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Fix list 18 item 3 (reviews/audit-sixth-4 fA1): what a trusted operation of a handle gives is classified by its type
// (one case per class of type): a conversion of the handle to ANOTHER class by value (here its const iterator) is no
// copy of the handle, so the handle is not followed and its making is reported (where the old engine reports the cast
// that removes const from what the const iterator gives). Marks: // W wrong, // C correct code.
#include "malterlib-actor-phase.h"
namespace NMib::NContainer
{
	template <typename T>
	struct TCSet
	{
		struct CIteratorConst { T const &operator * () const; CIteratorConst &operator ++ (); };
		struct CIterator
		{
			T &operator * () const;
			CIterator &operator ++ ();
			operator CIteratorConst () const; // W1: const, no parameter, a class by value: "Copies"
		};
		CIterator begin();
		CIterator end();
		CIteratorConst begin() const;
		CIteratorConst end() const;
	};
}
using namespace NMib::NContainer;
struct CVal { int m_X; };
inline CVal *g_pVal;
struct CActorF : CActor
{
	DMibSetInConstructor TCSet<CVal> m_SV;
	void f_Write() { auto It = m_SV.begin(); const_cast<CVal &>(*TCSet<CVal>::CIteratorConst(It)).m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:91: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:29: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_Kept() { auto It = m_SV.begin(); g_pVal = const_cast<CVal *>(&*TCSet<CVal>::CIteratorConst(It)); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:100: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:28: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_Temp() { const_cast<CVal &>(*TCSet<CVal>::CIteratorConst(m_SV.begin())).m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:66: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:66: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	CActorF() { auto It = m_SV.begin(); g_pVal = const_cast<CVal *>(&*TCSet<CVal>::CIteratorConst(It)); } // W (leaves the constructor)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:96: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:24: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	int f_Read() { auto It = m_SV.begin(); return (*It).m_X; } // C
	int f_ReadConverted() { auto It = m_SV.begin(); return (*TCSet<CVal>::CIteratorConst(It)).m_X; } // C (reported at the making: the conversion's result is another class)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:87: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:36: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
	void f_Local() { auto It = m_SV.begin(); TCSet<CVal>::CIteratorConst Ic = It; const_cast<CVal &>(*Ic).m_X = 1; } // W (local: reported at the making)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:76: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:29: warning: 'm_SV' is declared to change only while its object is made (DMibSetInConstructor), but is {{.*}}
};
