// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 354, static-storage finding 1: every gate judging an ARGUMENT takes
// its own type from one helper (argumentOwnType, argumentOwnReferent): the
// type as written, before any implicit conversion to a base or to `void *`,
// of a pointer the pointee's own class. A static argument whose own class
// holds a pointer doesn't make the stability credit's call given only what
// is stable (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CKey { int m_X; };
struct CKeyHolder : CKey { int *m_pInto; };
inline CKeyHolder g_Key;
DMibStaticStorage inline CKeyHolder *g_pKey = &g_Key;
inline CKey g_PlainKey;
namespace NR354A
{
	template <class T> struct TCVector
	{
		T const *f_Find(CKey const &_Key) const;
		T const *f_FindHolder(CKeyHolder const &_Key) const;
		T const *f_FindP(CKey const *_pKey) const;
		T const *f_FindVoid(void const *_pKey) const;
		T &operator [] (int);
	};
}
struct CTest : CActor
{
	TCFuture<int> f_A()
	{
		g_Key.m_pInto = &mp_Changing[0];
		int const *p = mp_Frozen.f_Find(g_Key);
		co_await fg_Suspend();
		co_return *p; // W (not reported by 26f5f16ff3ef): a static argument converted to a base that can't refer
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_B()
	{
		g_pKey->m_pInto = &mp_Changing[0];
		int const *p = mp_Frozen.f_FindP(g_pKey);
		co_await fg_Suspend();
		co_return *p; // W (not reported by 26f5f16ff3ef): a pointer converted to a base pointer
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_C()
	{
		g_Key.m_pInto = &mp_Changing[0];
		int const *p = mp_Frozen.f_FindVoid(&g_Key);
		co_await fg_Suspend();
		co_return *p; // W (not reported by 26f5f16ff3ef): a pointer converted to void const *
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Holder()
	{
		g_Key.m_pInto = &mp_Changing[0];
		int const *p = mp_Frozen.f_FindHolder(g_Key);
		co_await fg_Suspend();
		co_return *p; // W: control: the parameter of the holder's own type
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_Local()
	{
		CKeyHolder Local;
		Local.m_pInto = &mp_Changing[0];
		int const *p = mp_Frozen.f_Find(Local);
		co_await fg_Suspend();
		co_return *p; // W: control: a local argument
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other calls of the actor ca{{.*}}
	}
	TCFuture<int> f_PlainKey()
	{
		int const *p = mp_Frozen.f_Find(g_PlainKey);
		co_await fg_Suspend();
		co_return *p; // C: a static key that can't refer
	}
	NR354A::TCVector<int> const mp_Frozen;
	NR354A::TCVector<int> mp_Changing;
};
