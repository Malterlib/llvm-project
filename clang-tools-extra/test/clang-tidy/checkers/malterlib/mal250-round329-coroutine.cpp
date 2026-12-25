// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 329, thread-local finding 2: one routine tells what a coroutine is.
// Since K12 that is its body alone, never its result type: a declaration whose
// body isn't seen, whatever promise the language finds for its result type
// (through std::coroutine_traits, partial or explicit, or an inherited
// promise_type), isn't said to be one. Since R355 (c) it may be one by its
// declaration, so that the annotation isn't credited, which is reported. Whether
// a callee's body may run after the call returns is the same question of the
// declared result type (promiseResult): a view of a member declared
// DMibSetInConstructor given to such a callee in a constructor leaves (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
// Like TCAsyncGenerator: its promise only through a partial specialization.
template <typename T> struct TCAsyncGeneratorLike { struct CPromise; };
// Like TCWrapped: its promise only through an explicit specialization.
struct CWrappedLike { struct CPromise; };
// Its promise inherited from a base.
struct CPromiseBase { struct promise_type; };
struct CInheritedLike : CPromiseBase {};
namespace std
{
	template <typename T, typename ...tp_CArgs>
	struct coroutine_traits<TCAsyncGeneratorLike<T>, tp_CArgs...> { using promise_type = typename TCAsyncGeneratorLike<T>::CPromise; };
	template <>
	struct coroutine_traits<CWrappedLike> { using promise_type = CWrappedLike::CPromise; };
}
DMibReturnsThreadLocal TCAsyncGeneratorLike<CPlain *> fg_Generator(); // W its result has a promise: by its declaration it may be a coroutine, a body here or not (R355 (c))
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'fg_Generator' is declared DMibReturnsThreadLocal, but what it returns is a type with a promise, so by its declaration it may be a coroutine,{{.*}}
DMibReturnsThreadLocal CWrappedLike fg_Wrapped(); // W its result has a promise: by its declaration it may be a coroutine, a body here or not (R355 (c))
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'fg_Wrapped' is declared DMibReturnsThreadLocal, but what it returns is a type with a promise, so by its declaration it may be a coroutine, a{{.*}}
DMibReturnsThreadLocal CInheritedLike fg_Inherited(); // W its result has a promise: by its declaration it may be a coroutine, a body here or not (R355 (c))
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'fg_Inherited' is declared DMibReturnsThreadLocal, but what it returns is a type with a promise, so by its declaration it may be a coroutine,{{.*}}
struct CHolder
{
	DMibReturnsPart() TCAsyncGeneratorLike<int const *> f_Part(); // W its result has a promise: by its declaration it may be a coroutine, a body here or not (R355 (c))
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'f_Part' is declared DMibReturnsPart, but what it returns is a type with a promise, so by its declaration it may be a coroutine, and nothing {{.*}}
};
DMibReturnsThreadLocal CPlain *fg_NotCoroutine(); // C
CWrappedLike fg_Later(int &_Value);
TCAsyncGeneratorLike<int> fg_LaterGenerator(int &_Value);
CInheritedLike fg_LaterInherited(int &_Value);
int fg_Now(int &_Value);
TCFuture<int> &fg_FutureOf(int &_Value);
struct CSet
{
	DMibSetInConstructor int mp_Value = 0;
	CSet()
	{
		(void)fg_Now(mp_Value); // C
		(void)fg_FutureOf(mp_Value); // C a reference to a future: no promise for a reference
		(void)fg_Later(mp_Value); // W its result has a promise: its body may run after the call returns
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'CSet'{{.*}}
		(void)fg_LaterGenerator(mp_Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'CSet'{{.*}}
		(void)fg_LaterInherited(mp_Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'CSet'{{.*}}
	}
};
