// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 329, thread-local finding 2: one routine tells what a coroutine is: a
// definition whose body is a coroutine, or a result type for which the
// language finds a promise, also through std::coroutine_traits (partial or
// explicit) or an inherited promise_type (lines marked // W must warn, // C
// must stay clean).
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
DMibReturnsThreadLocal TCAsyncGeneratorLike<CPlain *> fg_Generator(); // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'fg_Generator' is a coroutine declared DMibReturnsThreadLocal{{.*}}
DMibReturnsThreadLocal CWrappedLike fg_Wrapped(); // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'fg_Wrapped' is a coroutine declared DMibReturnsThreadLocal{{.*}}
DMibReturnsThreadLocal CInheritedLike fg_Inherited(); // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'fg_Inherited' is a coroutine declared DMibReturnsThreadLocal{{.*}}
struct CHolder
{
	DMibReturnsPart() TCAsyncGeneratorLike<int const *> f_Part(); // W (not reported by 7424ffa413ed)
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'f_Part' is a coroutine declared to return a part{{.*}}
};
DMibReturnsThreadLocal CPlain *fg_NotCoroutine(); // C
