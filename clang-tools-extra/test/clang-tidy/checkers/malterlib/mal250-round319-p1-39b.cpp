// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-39b (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
namespace std
{
	template <typename T> T &&move(T &_V) { return static_cast<T &&>(_V); }
	template <typename T> void swap(T &_A, T &_B) { T Tmp(std::move(_A)); _A = std::move(_B); _B = std::move(Tmp); }
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:72: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:92: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	template <typename T, typename U> T exchange(T &_Obj, U &&_New) { T Old(std::move(_Obj)); _Obj = static_cast<U &&>(_New); return Old; }
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
}
struct CRes { CRes(); CRes(CRes &&); CRes &operator=(CRes &&); ~CRes(); };
struct CHolder
{
	CHolder();
	CHolder(CHolder &&) = default;
	CHolder &operator = (CHolder &&_Other) { return *this; }
	DMibSetInConstructor CRes m_Values;
};
struct CDefault
{
	DMibSetInConstructor NMib::NContainer::TCVector<int> m_Values;
};
struct CA : CActor
{
	void f_Exchange()
	{
		(void)std::exchange(mp_Holder, CHolder{}); // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}
	void f_Swap(CHolder &_Other)
	{
		std::swap(mp_Holder, _Other); // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}
	void f_SwapControl(CDefault &_Other)
	{
		std::swap(mp_Default, _Other); // W (audit of the differential) (restored after the audit of the differential) control
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}
	CHolder mp_Holder;
	CDefault mp_Default;
};
