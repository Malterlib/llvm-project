// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 342, entries-of finding 1: a key is PLAIN DATA, its own closed
// definition (arithmetic, an enumeration, bool, nullptr_t, arrays of them, a
// declared owner of plain data, a non-polymorphic class without a call
// operator whose bases and fields are plain data); no pointer of any kind,
// owning, shared or annotated static, no link (lines marked // W must warn in
// one of the two checks, // C must stay clean in both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
struct CRegistry { CEntry *m_pLast = nullptr; };
inline constexpr CRegistry gc_Registry{};
struct CStaticKey { DMibStaticStorage CRegistry const *m_pRegistry = &gc_Registry; };
struct CNumbersKey { int m_aValues[2] = {}; bool m_bFlag = false; };
namespace NR342 { template <typename T> struct TCUniquePointer { TCUniquePointer(); T *m_pObject = nullptr; T *operator -> () const; }; }
namespace NB
{
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		using value_type = T;
		T *f_Pop();
		void f_InsertLast(T *_p);
		T *f_FromShared(NMib::NStorage::TCSharedPointer<T> const &_pKey);
		T *f_FromShared(NMib::NStorage::TCSharedPointer<T> const &_pKey) const;
		T *f_FromUnique(NR342::TCUniquePointer<T> const &_pKey);
		T *f_FromUnique(NR342::TCUniquePointer<T> const &_pKey) const;
		T *f_FromStatic(CStaticKey const &_Key);
		T *f_FromStatic(CStaticKey const &_Key) const;
		T *f_FromName(NMib::NStr::CStr const &_Name);
		T *f_FromName(NMib::NStr::CStr const &_Name) const;
		T *f_FromNumbers(NMib::NContainer::TCVector<int> const &_Numbers);
		T *f_FromNumbers(NMib::NContainer::TCVector<int> const &_Numbers) const;
		T *f_FromPlain(CNumbersKey const &_Key);
		T *f_FromPlain(CNumbersKey const &_Key) const;
	};
}
struct CApp : CDistributedAppActor
{
	void f_Verify(NMib::NStorage::TCSharedPointer<CEntry> const &_pForeign)
	{
		mp_pCurrent = mp_Free.f_FromShared(_pForeign); // W a shared pointer isn't plain (the accessor's result not reported by b1c229ce66eb)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:38: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_pCurrent = mp_Free.f_FromUnique(NR342::TCUniquePointer<CEntry>()); // W a unique pointer isn't plain (the accessor's result not reported by b1c229ce66eb)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:38: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_pCurrent = mp_Free.f_FromStatic(CStaticKey{}); // W a static pointer isn't plain (the accessor's result not reported by b1c229ce66eb)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:38: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_pCurrent = mp_Free.f_FromName(NMib::NStr::CStr("Name")); // C
		mp_pCurrent = mp_Free.f_FromNumbers(NMib::NContainer::TCVector<int>()); // C
		mp_pCurrent = mp_Free.f_FromPlain(CNumbersKey{}); // C
	}
	TCFuture<int> f_Credit(NMib::NStorage::TCSharedPointer<CEntry> _pForeign)
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Free.f_FromShared(_pForeign);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:36: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		_pForeign.f_Clear();
		co_await fg_Suspend();
		co_return p->m_Value; // W (not reported by b1c229ce66eb)
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_CreditPlain()
	{
		auto Guard = co_await f_CheckDestroyedOnResume();
		CEntry *p = mp_Free.f_FromPlain(CNumbersKey{});
		co_await fg_Suspend();
		co_return p->m_Value; // C
	}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NB::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCurrent = nullptr;
};
