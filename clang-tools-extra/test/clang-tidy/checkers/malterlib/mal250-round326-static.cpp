// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 326, static-storage findings 1-4, F's type walk: a pointer or
// reference anywhere but a member declared DMibStaticStorage, an owner of any
// kind, a mutable member of anything but a number, and a virtual function
// whose result can refer to what isn't static make a referent not deeply
// static (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
template <typename T> struct TCBox { T m_Value; };
struct CBoxed { TCBox<int const *> m_Box; };
struct CAtomic { _Atomic(int *) m_pValue; };
struct CInner { NMib::NContainer::TCVector<int> m_Values; int m_nValues = 0; };
struct CMutableOwner { mutable CInner m_Inner; };
struct CMutableNumber { mutable int m_nCached = 0; };
struct ICSource { virtual int const *f_Get() const = 0; };
struct ICDeclared { DMibStaticStorage virtual int const *f_Get() const = 0; virtual int f_Count() const = 0; };
struct CValue { int m_Value = 0; };
struct ICValue { virtual CValue f_Describe() const = 0; };
struct ICOwning { virtual CInner f_Describe() const = 0; };
struct CNameStrPtr { char const *m_pStr = nullptr; };
struct CDescription { NMib::NContainer::TCVector<int> m_Numbers; NMib::NStr::CStr m_Name; DMibStaticStorage CValue const *m_pStatic = nullptr; };
struct CRawDescription { int const *m_pValue = nullptr; };
struct CViewDescription { CNameStrPtr m_Name; };
struct CPointersDescription { NMib::NContainer::TCVector<int const *> m_Values; };
struct ICDescribed { virtual CDescription f_Describe() const = 0; };
struct ICRaw { virtual CRawDescription f_Describe() const = 0; };
struct ICView { virtual CViewDescription f_Describe() const = 0; };
struct ICPointers { virtual CPointersDescription f_Describe() const = 0; };
struct ICReference { virtual CValue const &f_Get() const = 0; };

// 1: a pointer met elsewhere than an annotated member.
TCFuture<int> fg_Pointer(DMibStaticStorage int const *const *_ppValue) // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: TCFuture coroutine 'fg_Pointer' uses '_ppValue' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: note: '_ppValue' is declared DMibStaticStorage, but what it refers to isn't deeply static, so the annotation credits nothing here: it is a pointer or reference that isn't a member declared DMibStaticStorage
{
	co_await fg_Wait();
	co_return **_ppValue;
}
TCFuture<int> fg_Argument(DMibStaticStorage CBoxed const *_pBoxed) // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: TCFuture coroutine 'fg_Argument' uses '_pBoxed' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: note: {{.*}}'m_Box' of 'CBoxed' is given a pointer or reference as a template argument
{
	co_await fg_Wait();
	co_return *_pBoxed->m_Box.m_Value;
}
TCFuture<int> fg_Atomic(DMibStaticStorage CAtomic const *_pAtomic) // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_Atomic' uses '_pAtomic' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: note: {{.*}}'m_pValue' of 'CAtomic' is an atomic of a pointer
{
	co_await fg_Wait();
	co_return _pAtomic->m_pValue != nullptr;
}
// 2, 3: no owner at all, and a mutable member only of a number.
TCFuture<int> fg_Owner(DMibStaticStorage CInner const *_pValues) // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: TCFuture coroutine 'fg_Owner' uses '_pValues' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:56: note: {{.*}}'m_Values' of 'CInner' is an owner, whose data other code can change
{
	co_await fg_Wait();
	co_return _pValues->m_nValues;
}
TCFuture<int> fg_MutableOwner(DMibStaticStorage CMutableOwner const *_pOwner) // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: TCFuture coroutine 'fg_MutableOwner' uses '_pOwner' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: note: {{.*}}'m_Inner' of 'CMutableOwner' is mutable and not a number or an enumeration
{
	co_await fg_Wait();
	co_return _pOwner->m_Inner.m_nValues;
}
TCFuture<int> fg_MutableNumber(DMibStaticStorage CMutableNumber const *_pNumber) // C
{
	co_await fg_Wait();
	co_return _pNumber->m_nCached;
}
// 4: a class with virtual functions only when none can give what refers to
// what isn't static.
TCFuture<int> fg_Virtual(DMibStaticStorage ICSource const *_pSource) // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: TCFuture coroutine 'fg_Virtual' uses '_pSource' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: note: {{.*}}'f_Get' of 'ICSource' is virtual and gives a pointer or reference not declared DMibStaticStorage
{
	int const *pValue = _pSource->f_Get();
	co_await fg_Wait();
	co_return *pValue;
}
TCFuture<int> fg_VirtualDeclared(DMibStaticStorage ICDeclared const *_pSource) // C
{
	co_await fg_Wait();
	co_return *_pSource->f_Get() + _pSource->f_Count();
}
TCFuture<int> fg_VirtualValue(DMibStaticStorage ICValue const *_pSource) // C
{
	co_await fg_Wait();
	co_return _pSource->f_Describe().m_Value;
}
// A value returned by value is the caller's own: owners in it are fine; it
// must only not refer elsewhere (round 326, the corrected F).
TCFuture<int> fg_VirtualOwning(DMibStaticStorage ICOwning const *_pSource) // C a vector of numbers
{
	co_await fg_Wait();
	(void)_pSource->f_Describe();
	co_return 0;
}
TCFuture<int> fg_Described(DMibStaticStorage ICDescribed const *_pSource) // C a vector, a string and an annotated pointer
{
	co_await fg_Wait();
	(void)_pSource->f_Describe();
	co_return 0;
}
TCFuture<int> fg_Raw(DMibStaticStorage ICRaw const *_pSource) // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: TCFuture coroutine 'fg_Raw' uses '_pSource' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: note: {{.*}}'f_Describe' of 'ICRaw' is virtual and gives a value that can refer to what isn't static
{
	co_await fg_Wait();
	(void)_pSource->f_Describe();
	co_return 0;
}
TCFuture<int> fg_View(DMibStaticStorage ICView const *_pSource) // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: TCFuture coroutine 'fg_View' uses '_pSource' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: note: {{.*}}'f_Describe' of 'ICView' is virtual and gives a value that can refer to what isn't static
{
	co_await fg_Wait();
	(void)_pSource->f_Describe();
	co_return 0;
}
TCFuture<int> fg_Pointers(DMibStaticStorage ICPointers const *_pSource) // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: TCFuture coroutine 'fg_Pointers' uses '_pSource' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: note: {{.*}}'f_Describe' of 'ICPointers' is virtual and gives a value that can refer to what isn't static
{
	co_await fg_Wait();
	(void)_pSource->f_Describe();
	co_return 0;
}
TCFuture<int> fg_Reference(DMibStaticStorage ICReference const *_pSource) // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: TCFuture coroutine 'fg_Reference' uses '_pSource' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: note: {{.*}}'f_Get' of 'ICReference' is virtual and gives a pointer or reference not declared DMibStaticStorage
{
	co_await fg_Wait();
	co_return _pSource->f_Get().m_Value;
}
