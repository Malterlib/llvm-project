// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 328, static-storage findings 3-5, F's type walk: an owner's keys, a
// virtual function's out-parameter, and a class nested in a class template
// specialization (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
// 3: of an owner in a by-value result its keys count too.
struct ICKeys { virtual NMib::NContainer::TCMap<int const *, int> f_Get() const = 0; };
struct ICValues { virtual NMib::NContainer::TCMap<int, int> f_Get() const = 0; };
TCFuture<int> fg_Keys(DMibStaticStorage ICKeys const *_pSource) // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: TCFuture coroutine 'fg_Keys' uses '_pSource' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: note: {{.*}}'f_Get' of 'ICKeys' is virtual and gives a value that can refer to what isn't static
{
	co_await fg_Wait();
	(void)_pSource->f_Get();
	co_return 0;
}
TCFuture<int> fg_Values(DMibStaticStorage ICValues const *_pSource) // C
{
	co_await fg_Wait();
	(void)_pSource->f_Get();
	co_return 0;
}
// 4: a virtual function's out-parameter.
struct ICOut { virtual void f_Get(int const *&_pOut) const = 0; };
struct ICOutNumber { virtual void f_Get(int &_Out) const = 0; };
TCFuture<int> fg_Out(DMibStaticStorage ICOut const *_pSource) // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: TCFuture coroutine 'fg_Out' uses '_pSource' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: note: {{.*}}'_pOut' of 'ICOut' is a parameter of a virtual function through which it can give what can refer to what isn't static
{
	co_await fg_Wait();
	int const *p = nullptr;
	_pSource->f_Get(p);
	co_return *p;
}
TCFuture<int> fg_OutNumber(DMibStaticStorage ICOutNumber const *_pSource) // C
{
	co_await fg_Wait();
	int Value = 0;
	_pSource->f_Get(Value);
	co_return Value;
}
// 5: a class nested in a class template specialization answers for the
// template arguments of the enclosing one.
template <typename T> struct TCOuter { struct CStorage { unsigned char m_Bytes[16]; }; };
struct CNested { TCOuter<int const *>::CStorage m_Storage; };
TCFuture<int> fg_Nested(DMibStaticStorage CNested const *_pNested) // W (not reported by f96f1eb2df4c)
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_Nested' uses '_pNested' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: note: {{.*}}is given a pointer or reference as a template argument
{
	co_await fg_Wait();
	co_return _pNested->m_Storage.m_Bytes[0];
}
