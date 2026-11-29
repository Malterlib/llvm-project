// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 352, static-storage finding 2: an argument the language gives to a
// parameter of a resolved declaration without a written call is bound like
// any other, for every parameter annotation: the placement arguments of
// `new` to `operator new` (after the size), a coroutine's parameters to the
// promise's constructor, the co_await operand to await_transform (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
using size_t = decltype(sizeof 0);
struct CDescription { int m_Id = 0; };
inline constexpr CDescription gc_D{1};
struct CNode
{
	static void *operator new(size_t _Size, DMibStaticStorage CDescription const *_pTag);
	static void operator delete(void *_p, DMibStaticStorage CDescription const *_pTag);
	static void operator delete(void *_p);
	int m_X = 0;
};
void *operator new(size_t _Size, DMibStaticStorage CDescription const *_pTag, int _Dummy);
void fg_New()
{
	CDescription Local;
	auto *p = new (&Local) CNode; // W (not reported by d30e1c652e01): a placement argument
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_pTag' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it {{.*}}
	auto *q = new (&Local, 1) int; // W (not reported by d30e1c652e01): of a free operator new
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_pTag' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it {{.*}}
	auto *r = new (&gc_D) CNode; // C
	(void)p;
	(void)q;
	(void)r;
}
struct CTask
{
	struct promise_type
	{
		promise_type(DMibStaticStorage CDescription const *_pTag);
		CTask get_return_object();
		std::suspend_never initial_suspend() noexcept;
		std::suspend_never final_suspend() noexcept;
		void return_void();
		void unhandled_exception();
		std::suspend_never await_transform(DMibStaticStorage CDescription const *_pTag);
	};
};
CTask fg_Co(CDescription const *_p) // W (not reported by d30e1c652e01): the promise is made from _p
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: '_pTag' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it {{.*}}
{
	CDescription Local;
	co_await &Local; // W (not reported by d30e1c652e01): await_transform's annotated parameter
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_pTag' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it {{.*}}
	co_await &gc_D; // C
	co_return;
}
CTask fg_CoStatic(DMibStaticStorage CDescription const *_p) // C
{
	co_return;
}
struct CEntry { int m_Value = 0; };
inline CEntry g_Foreign;
template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); };
struct CPoolTask
{
	struct promise_type
	{
		promise_type() = default;
		promise_type(promise_type const &) = delete;
		promise_type &operator = (promise_type const &) = delete;
		CPoolTask get_return_object();
		std::suspend_never initial_suspend() noexcept;
		std::suspend_never final_suspend() noexcept;
		void return_void();
		void unhandled_exception();
		std::suspend_never await_transform(DMibActorEntriesOf(mp_Pool) CEntry *_pEntry);
		DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	};
};
CPoolTask fg_Pooled()
{
	co_await &g_Foreign; // W (not reported by d30e1c652e01): not an entry, given to await_transform
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_pEntry' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may{{.*}}
	co_return;
}
