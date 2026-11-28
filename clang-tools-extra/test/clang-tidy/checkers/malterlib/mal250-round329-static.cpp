// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 329, static-storage finding 3: every parameter of a virtual function,
// one reference or pointer and const stripped, can't refer, and none holds a
// callable (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct COutSlot { int const **m_ppOut = nullptr; };
struct CMutablePointer { mutable int const *m_pCache = nullptr; };
struct ICSlotByValue { virtual void f_Get(COutSlot _Out) const = 0; };
struct ICCallable { virtual void f_Get(NMib::NFunction::TCFunction<void (int const *)> const &_fOut) const = 0; };
struct ICMutable { virtual void f_Get(CMutablePointer const &_Out) const = 0; };
struct ICFine { virtual void f_Get(int _Value, int &_Out, int const *_pIn) const = 0; };
TCFuture<int> fg_SlotByValue(DMibStaticStorage ICSlotByValue const *_pSource) // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: TCFuture coroutine 'fg_SlotByValue' uses '_pSource' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: note: {{.*}}'_Out' of 'ICSlotByValue' is a parameter of a virtual function through which it can give what can refer to what isn't static
{
	co_await fg_Wait();
	(void)_pSource;
	_pSource->f_Get(COutSlot());
	co_return 0;
}
TCFuture<int> fg_Callable(DMibStaticStorage ICCallable const *_pSource) // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: TCFuture coroutine 'fg_Callable' uses '_pSource' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: note: {{.*}}'_fOut' of 'ICCallable' is a parameter of a virtual function that holds a callable
{
	co_await fg_Wait();
	_pSource->f_Get(nullptr);
	co_return 0;
}
TCFuture<int> fg_Mutable(DMibStaticStorage ICMutable const *_pSource) // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: TCFuture coroutine 'fg_Mutable' uses '_pSource' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: note: {{.*}}'_Out' of 'ICMutable' is a parameter of a virtual function through which it can give what can refer to what isn't static
{
	co_await fg_Wait();
	_pSource->f_Get(CMutablePointer());
	co_return 0;
}
TCFuture<int> fg_Fine(DMibStaticStorage ICFine const *_pSource) // C
{
	co_await fg_Wait();
	int Out = 0;
	_pSource->f_Get(1, Out, nullptr);
	co_return Out;
}
