// RUN: %check_clang_tidy -check-suffix=PARAMETER -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 341, static-storage findings 1-3: in list F the DMibIntrusiveLink
// exemption covers a link class's own data members only, its virtual
// functions (declared or inherited) always judged; a virtual function's
// parameter holds a callable wherever the key walk finds one; a by-copy
// capture of a by-copy capture is resolved through each non-mutable copy to
// where the OUTER lambda was made (lines marked // W must warn in one of the
// two checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
template <class T> int fg_Use(T const &);
struct DMibIntrusiveLink CLink { virtual int const *f_Get() const; CLink *m_pNext = nullptr; };
struct CViaLink : CLink { int m_X = 0; };
struct CHoldsLink { CLink m_Link; int m_X = 0; };
struct DMibIntrusiveLink CPlainLink { CPlainLink *m_pNext = nullptr; };
struct CViaPlainLink : CPlainLink { int m_X = 0; };
TCFuture<int> fg_ViaLink(DMibStaticStorage CViaLink const *_p) { co_await fg_Wait(); co_return _p->m_X; } // W (not reported by aecc98026695) an inherited virtual function
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:60: warning: TCFuture coroutine 'fg_ViaLink' uses '_p' after a suspension, but it takes it as 'const CV{{.*}}
TCFuture<int> fg_HoldsLink(DMibStaticStorage CHoldsLink const *_p) { co_await fg_Wait(); co_return _p->m_X; } // W (not reported by aecc98026695) the member's virtual function
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:64: warning: TCFuture coroutine 'fg_HoldsLink' uses '_p' after a suspension, but it takes it as 'const {{.*}}
TCFuture<int> fg_ViaPlainLink(DMibStaticStorage CViaPlainLink const *_p) { co_await fg_Wait(); co_return _p->m_X; } // C the link's own data members exempt
struct CCallback { void (*m_pfOut)(int const *); };
struct CVisitor { void operator()(int const *) const; };
struct CWrapVisitor { CVisitor m_Visitor; };
struct CA { virtual void f_Visit(CCallback const &_Callback) const; int m_X = 0; };
struct CB { virtual void f_Visit(void (*_pf)(int const *)) const; int m_X = 0; };
struct CC { virtual void f_Visit(CWrapVisitor const &_Wrap) const; int m_X = 0; };
struct CD { virtual void f_Visit(CVisitor const &_Visitor) const; int m_X = 0; };
TCFuture<int> fg_A(DMibStaticStorage CA const *_p) { co_await fg_Wait(); co_return fg_Use(*_p); } // W (not reported by aecc98026695) a wrapped function pointer
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:48: warning: TCFuture coroutine 'fg_A' uses '_p' after a suspension, but it takes it as 'const CA *', w{{.*}}
TCFuture<int> fg_B(DMibStaticStorage CB const *_p) { co_await fg_Wait(); co_return fg_Use(*_p); } // W
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:48: warning: TCFuture coroutine 'fg_B' uses '_p' after a suspension, but it takes it as 'const CB *', w{{.*}}
TCFuture<int> fg_C(DMibStaticStorage CC const *_p) { co_await fg_Wait(); co_return fg_Use(*_p); } // W (not reported by aecc98026695) a wrapped functor
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:48: warning: TCFuture coroutine 'fg_C' uses '_p' after a suspension, but it takes it as 'const CC *', w{{.*}}
TCFuture<int> fg_D(DMibStaticStorage CD const *_p) { co_await fg_Wait(); co_return fg_Use(*_p); } // W
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:48: warning: TCFuture coroutine 'fg_D' uses '_p' after a suspension, but it takes it as 'const CD *', w{{.*}}
// Copies of copies (list B).
int g_Int;
struct CHolder { DMibStaticStorage int const *m_p = nullptr; };
void fg_Copies()
{
	int Local = 0;
	{
		int const *p = &Local;
		auto Outer = [p] { return [p] { CHolder H; H.m_p = p; }; }; // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:54: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but wh{{.*}}
		p = &g_Int;
		Outer()();
	}
	{
		int const *p = &g_Int;
		auto Outer = [p] { return [p] { CHolder H; H.m_p = p; }; }; // C (reported by aecc98026695)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:54: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is give{{.*}}
		p = &Local;
		Outer()();
	}
	{
		int const *p = &g_Int;
		auto Outer = [&p] { return [p] { CHolder H; H.m_p = p; }; }; // W by reference outside
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:55: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but wh{{.*}}
		p = &Local;
		Outer()();
	}
	{
		int const *p = &g_Int;
		auto Outer = [p]() mutable { return [p] { CHolder H; H.m_p = p; }; }; // W a mutable copy
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:64: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but wh{{.*}}
		p = &Local;
		Outer()();
	}
}
