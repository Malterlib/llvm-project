// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 331, static-storage finding 2: a C-variadic virtual function
// refuses the class as deeply static (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CVariadic { virtual void f_Get(...) const; int m_Value = 0; };
struct CFixed { virtual void f_Get(int) const; int m_Value = 0; };
TCFuture<int> fg_Variadic(DMibStaticStorage CVariadic const *_pVariadic) // W (not reported by 71f421aa469d)
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: TCFuture coroutine 'fg_Variadic' uses '_pVariadic' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: note: {{.*}}'f_Get' of 'CVariadic' is virtual and C-variadic, which can be given anything to hand out
{
	co_await fg_Wait();
	co_return _pVariadic->m_Value;
}
TCFuture<int> fg_Fixed(DMibStaticStorage CFixed const *_pFixed) // C
{
	co_await fg_Wait();
	co_return _pFixed->m_Value;
}
