// RUN: %check_clang_tidy -check-suffix=PARAMETER -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 345, static-storage finding 1: a class defined inside a lambda's
// body, at any depth, is refused by the type walks (not deeply static, can
// refer, not a key, may hold a callable), wherever the lambda is written; a
// class local to an ordinary function keeps round 343's rule (lines marked
// // W must warn in one of the checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
template <class T> int fg_Use(T const &);
template <typename T> auto fg_Trailing() -> decltype([] { struct CStorage { alignas(T) unsigned char m_Bytes[sizeof(T)]; }; return CStorage{}; }());
struct CMaker { template <typename T> static auto fs_Make() -> decltype([] { struct CStorage { alignas(T) unsigned char m_Bytes[sizeof(T)]; }; return CStorage{}; }()); };
template <typename T> decltype([] { struct CStorage { alignas(T) unsigned char m_Bytes[sizeof(T)]; }; return CStorage{}; }()) g_Storage{};
inline auto g_fPlain = [] { struct CStorage { int m_Value; }; return CStorage{}; };
template <typename T> auto fg_Function() { struct CStorage { alignas(T) unsigned char m_Bytes[sizeof(T)]; }; return CStorage{}; }
struct CTrailing { decltype(fg_Trailing<int const *>()) m_Storage; };
struct CMember { decltype(CMaker::fs_Make<int const *>()) m_Storage; };
struct CVariable { decltype(g_Storage<int const *>) m_Storage; };
struct CPlainLambda { decltype(g_fPlain()) m_Storage; };
struct CFunction { decltype(fg_Function<int>()) m_Storage; };
struct CFunctionPointer { decltype(fg_Function<int const *>()) m_Storage; };
TCFuture<int> fg_ATrailing(DMibStaticStorage CTrailing const *_p) { co_await fg_Wait(); co_return _p->m_Storage.m_Bytes[0]; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:63: warning: TCFuture coroutine 'fg_ATrailing' uses '_p' after a suspension, but it takes it as 'const {{.*}}
TCFuture<int> fg_AMember(DMibStaticStorage CMember const *_p) { co_await fg_Wait(); co_return _p->m_Storage.m_Bytes[0]; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:59: warning: TCFuture coroutine 'fg_AMember' uses '_p' after a suspension, but it takes it as 'const CM{{.*}}
TCFuture<int> fg_AVariable(DMibStaticStorage CVariable const *_p) { co_await fg_Wait(); co_return _p->m_Storage.m_Bytes[0]; } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:63: warning: TCFuture coroutine 'fg_AVariable' uses '_p' after a suspension, but it takes it as 'const {{.*}}
TCFuture<int> fg_APlainLambda(DMibStaticStorage CPlainLambda const *_p) { co_await fg_Wait(); co_return _p->m_Storage.m_Value; } // W (not reported by 9a278adf2dd9): refused wherever the lambda is
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:69: warning: TCFuture coroutine 'fg_APlainLambda' uses '_p' after a suspension, but it takes it as 'con{{.*}}
TCFuture<int> fg_AFunction(DMibStaticStorage CFunction const *_p) { co_await fg_Wait(); co_return _p->m_Storage.m_Bytes[0]; } // C a class local to an ordinary function
TCFuture<int> fg_AFunctionPointer(DMibStaticStorage CFunctionPointer const *_p) { co_await fg_Wait(); co_return _p->m_Storage.m_Bytes[0]; } // W by round 343's rule
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:77: warning: TCFuture coroutine 'fg_AFunctionPointer' uses '_p' after a suspension, but it takes it as {{.*}}
// A virtual by-value result.
struct ICTrailing { virtual decltype(fg_Trailing<int const *>()) f_Get() const = 0; };
TCFuture<int> fg_Virtual(DMibStaticStorage ICTrailing const *_p) { co_await fg_Wait(); co_return fg_Use(*_p); } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:62: warning: TCFuture coroutine 'fg_Virtual' uses '_p' after a suspension, but it takes it as 'const IC{{.*}}
// The key test.
using CLambdaKey = decltype(g_fPlain());
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
namespace NR345
{
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		using value_type = T;
		T *f_Pop();
		void f_InsertLast(T *_p);
		T *f_FromKey(CLambdaKey const &_Key);
		T *f_FromKey(CLambdaKey const &_Key) const;
	};
}
struct CApp : CDistributedAppActor
{
	void f_Verify() { mp_pCurrent = mp_Free.f_FromKey(CLambdaKey{}); } // W (not reported by 9a278adf2dd9)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:34: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:52: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR345::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCurrent = nullptr;
};
