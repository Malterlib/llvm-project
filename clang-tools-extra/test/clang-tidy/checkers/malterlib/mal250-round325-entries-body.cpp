// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 325, entries-of finding 5: the DMibActorEntriesOf credit never
// depends on a callee's body; a member function of an entry gives a part of
// it only declared DMibReturnsPart, and since round 343 not even then:
// DMibReturnsPart gives the "never changes" credit only (lines marked // W
// must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry
{ CIntrusiveTestLink m_TestLink; // the intrusive form needs a link (round 327)
	int &f_Body() { return m_Value; }
	DMibReturnsPart() int &f_Declared();
	int m_Value = 0;
};
namespace NR325
{
	template <typename T> struct TCLinkedList { T &f_InsertLast(); T *f_GetFirst(); void f_Clear(); };
	template <typename T> struct DMibIntrusiveCollection TCPopList { T *f_Pop(); void f_InsertLast(T *_p); };
}
struct CBodies : CPhaseActor
{
	TCFuture<int> f_ByBody()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		int *p = &mp_Free.f_Pop()->f_Body();
		co_await fg_Suspend();
		co_return *p; // W (not reported by 089697b9a0c8)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_ByDeclaration()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		int *p = &mp_Free.f_Pop()->f_Declared();
		co_await fg_Suspend();
		co_return *p; // W (round 343): DMibReturnsPart gives the "never changes" credit only; called on an entry merely kept alive, its part can be an element of an owner in it, which can change while the entry stays
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_ByMember()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		int *p = &mp_Free.f_Pop()->m_Value;
		co_await fg_Suspend();
		co_return *p; // C
	}
	DMibActorEntries(Destroy) NR325::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR325::TCPopList<CEntry> mp_Free;
};
