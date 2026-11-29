// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 355, stable-members finding 1: in a constructor, "a non-const view of
// M given to a call is only a change made while constructing" is an
// ALLOW-LIST (changeWhileConstructing): a callee known directly, what is
// given bound to a declared parameter, not declared kept, a declared result
// that isn't a future or another coroutine type, not an actor call. Anything
// else is a view that leaves (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-concurrency.h"
namespace NR355C { template <typename T> struct TCVector { T &operator [] (int); void f_Clear(); TCFuture<void> f_Async(); }; }
using CVector = NR355C::TCVector<int>;
TCFuture<void> fg_Clear(CVector &_Vector);
TCFuture<void> fg_ClearV(int, ...);
void fg_Keep(DMibKeepsArgument CVector &_Vector);
void fg_Fill(CVector &_Vector);
void fg_FillV(int, ...);
struct CApp : CActor
{
	CApp()
	{
		auto pf = fg_Clear;
		pf(mp_Own); // W (not reported by 8fe8fa338d25): a coroutine through a function pointer
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Own' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		fg_ClearV(0, &mp_Own); // W (not reported by 8fe8fa338d25): an extra argument of a variadic coroutine
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Own' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		auto pm = &CVector::f_Async;
		(mp_Own.*pm)(); // W (not reported by 8fe8fa338d25): a coroutine member function through a pointer to member
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Own' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		auto pKeep = fg_Keep;
		pKeep(mp_Own); // W (not reported by 8fe8fa338d25): a keeping callee through a function pointer
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Own' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		auto &rf = fg_Fill;
		rf(mp_Own); // W (not reported by 8fe8fa338d25): an ordinary callee through a reference to function
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Own' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		fg_FillV(0, &mp_Own); // W (not reported by 8fe8fa338d25): an extra argument of an ordinary variadic function
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Own' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		auto pClear = &CVector::f_Clear;
		(mp_Own.*pClear)(); // W (not reported by 8fe8fa338d25): an ordinary member function through a pointer to member
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Own' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		fg_Clear(mp_Own); // W: control: a coroutine called directly
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Own' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		fg_Keep(mp_Own); // W: control: a keeping callee called directly
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Own' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'C{{.*}}
		fg_Fill(mp_Own); // C: an ordinary synchronous callee called directly
		mp_Own.f_Clear(); // C: an ordinary member function called directly
	}
	void f_Later()
	{
		auto pf = fg_Clear;
		pf(mp_Own); // W: outside the constructor
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Own' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f{{.*}}
	}
	DMibSetInConstructor CVector mp_Own;
};
