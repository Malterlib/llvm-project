// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 344, stable-members finding 2: "a call given a callable" uses the one
// holds-a-callable-anywhere test (a closure, a function pointer or
// reference, a pointer to member function, a class with a call operator, any
// of those wrapped) in list A3 and A4: a free function with a const twin
// given a callable changes M too (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
struct CElem { void f_Reset(); int m_Value; };
struct CWrap { void (*m_pFunction)(CElem &); };
namespace NR344
{
	template <typename T> struct TCVector
	{
		T &operator [] (int);
		T const &operator [] (int) const;
		template <typename F> void f_Each(F _f);
		template <typename F> void f_Each(F _f) const;
		void f_EachWrapped(CWrap _Wrap);
		void f_EachWrapped(CWrap _Wrap) const;
		void f_EachMember(void (CElem::*_pfMember)());
		void f_EachMember(void (CElem::*_pfMember)()) const;
		int f_Size();
		int f_Size() const;
	};
	template <typename T, typename F> void fg_Each(TCVector<T> &_Vector, F _f);
	template <typename T, typename F> void fg_Each(TCVector<T> const &_Vector, F _f);
	void fg_EachPointer(TCVector<CElem> &_Vector, void (*_pf)(CElem &));
	void fg_EachPointer(TCVector<CElem> const &_Vector, void (*_pf)(CElem &));
	template <typename T> int fg_Size(TCVector<T> &_Vector);
	template <typename T> int fg_Size(TCVector<T> const &_Vector);
}
void fg_Reset(CElem &);
struct CApp : CPhaseActor
{
	void f_Member() { mp_Fixed.f_Each([](CElem &_Elem) { _Elem.m_Value = 5; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_Wrapped() { mp_Fixed.f_EachWrapped(CWrap{&fg_Reset}); } // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_MemberPointer() { mp_Fixed.f_EachMember(&CElem::f_Reset); } // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_Free() { NR344::fg_Each(mp_Fixed, [](CElem &_Elem) { _Elem.m_Value = 5; }); } // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_FreePointer() { NR344::fg_EachPointer(mp_Fixed, &fg_Reset); } // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	int f_Sizes() { return mp_Fixed.f_Size() + NR344::fg_Size(mp_Fixed); } // W (audit of the differential) a const twin given no callable
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	DMibSetInConstructor NR344::TCVector<CElem> mp_Fixed;
};
