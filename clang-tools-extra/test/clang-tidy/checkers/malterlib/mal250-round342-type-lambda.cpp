// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 342, stable-members finding 1: a lambda written in a type (the
// operand of a decltype, at namespace or class scope, in a trailing return
// type, a default template argument, or a variable's declared type in a
// function) is reached by no body walk, and its closure type can be made and
// called elsewhere: its call operator is a verification root of its own, a
// lambda that leaves; and list A3's const-twin allowance doesn't apply to a
// call given a callable (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
namespace NT
{
	template <typename T> struct TCVector
	{
		T &operator [] (int);
		T const &operator [] (int) const;
		void f_Clear();
		template <typename F> void f_ForEach(F &&_f);
		template <typename F> void f_ForEach(F &&_f) const;
		int *f_Data();
		int const *f_Data() const;
	};
}
struct CApp : CActor
{
	void f_Clear();
	void f_Local();
	void f_ForEach();
	DMibSetInConstructor NT::TCVector<int> m_Fixed;
};
using TClear = decltype([](CApp &_App) { _App.m_Fixed.f_Clear(); }); // W (not reported by b1c229ce66eb)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
inline void CApp::f_Clear() { TClear{}(*this); }
struct CHolder
{
	using TMember = decltype([](CApp &_App) { _App.m_Fixed.f_Clear(); }); // W (not reported by b1c229ce66eb)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
};
auto fg_Trailing() -> decltype([](CApp &_App) { _App.m_Fixed.f_Clear(); }); // W (not reported by b1c229ce66eb)
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
template <typename F = decltype([](CApp &_App) { _App.m_Fixed.f_Clear(); })> void fg_Default(CApp &_App) { F{}(_App); } // W: in a template's parameter list the lambda's own parents are taken from a walk of its body (it was "not analysed" before)
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
inline void fg_UseDefault(CApp &_App) { fg_Default(_App); }
inline void CApp::f_Local()
{
	decltype([](CApp &_App) { _App.m_Fixed.f_Clear(); }) Clear; // W (not reported by b1c229ce66eb)
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	Clear(*this);
	[](CApp &_App) { (void)_App.m_Fixed.f_Data(); }(*this); // C a read through the const twin
}
inline void CApp::f_ForEach()
{
	m_Fixed.f_ForEach([](int &_Value) { _Value = 9; }); // W (not reported by b1c229ce66eb) given a callable
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
}
