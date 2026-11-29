// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 340, stable-members finding 1: a range-for has no rule of its own
// for its loop variable: it is a local made from the current element,
// judged by exactly the rules for the same declaration written by hand, the
// hidden iterator an iterator of the range (lines marked // W must warn in
// one of the two checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NT
{
	template <typename T> struct TCVector
	{
		T &operator [] (int);
		T const &operator [] (int) const;
		T *begin();
		T const *begin() const;
		T *end();
		T const *end() const;
		void f_Insert(T const &);
		T *m_pData;
	};
	template <typename T> struct TCProxied
	{
		struct CProxy { CProxy &operator = (T const &); };
		struct CIterator
		{
			CProxy operator * () const;
			CIterator &operator ++ ();
			bool operator != (CIterator const &) const;
		};
		CIterator begin();
		CIterator begin() const;
		CIterator end();
		CIterator end() const;
	};
}
struct CWrapper { CWrapper(int &_r) : m_p(&_r) {} int *m_p; };
struct CView { int *m_p; };
struct CElement { int m_X; operator CView() { return {&m_X}; } };
struct CGrower { CGrower(NT::TCVector<int> &_Vector) { _Vector.f_Insert(1); } };
struct CApp : CPhaseActor
{
	DMibSetInConstructor NT::TCVector<int> m_V;
	DMibSetInConstructor NT::TCVector<CElement> m_E;
	DMibSetInConstructor int m_aArray[4];
	DMibSetInConstructor NT::TCProxied<int> m_Proxied;
	DMibSetInConstructor NT::TCVector<NT::TCVector<int>> m_Vectors;
	void f_Converting() { for (CWrapper w : m_V) *w.m_p = 1; } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:40: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_ConversionFunction() { for (CView v : m_E) *v.m_p = 2; } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:45: warning: 'm_E' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_ConvertingConst() { for (CWrapper const &w : m_V) *w.m_p = 3; } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:52: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_ConvertingRvalue() { for (CWrapper &&w : m_V) *w.m_p = 4; } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:48: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_ConversionConst() { for (CView const &v : m_E) *v.m_p = 5; } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:49: warning: 'm_E' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	void f_Proxy() { for (auto &&x : m_Proxied) x = 6; } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:33: warning: 'm_Proxied' is declared to change only while its object is made (DMibSetInConstructor), bu{{.*}}
	void f_Array() { for (CWrapper w : m_aArray) *w.m_p = 7; } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:35: warning: 'm_aArray' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_Grow() { for (CGrower Grower : m_Vectors) (void)Grower; } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:38: warning: 'm_Vectors' is declared to change only while its object is made (DMibSetInConstructor), bu{{.*}}
	void f_Written() { CWrapper w = m_aArray[0]; *w.m_p = 8; } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:34: warning: 'm_aArray' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	int f_ByValue() { int Sum = 0; for (int Value : m_V) Sum += Value; return Sum; } // C
	int f_ByConstReference() { int Sum = 0; for (int const &Value : m_V) Sum += Value; return Sum; } // C
	void f_ByReference() { for (int &Value : m_V) Value = 0; } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:48: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is c{{.*}}
	int f_ArrayByValue() { int Sum = 0; for (int Value : m_aArray) Sum += Value; return Sum; } // C
	TCFuture<int> f_Hold()
	{
		int const *p = &m_Vectors[0][0];
		co_await fg_Suspend();
		co_return *p; // C credited, as each change of m_Vectors is reported above
	}
};
