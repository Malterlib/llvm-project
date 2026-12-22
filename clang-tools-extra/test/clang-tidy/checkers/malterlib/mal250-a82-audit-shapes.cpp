// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 82 item 1, the real-code audits' last false reports and probe P02, at the default:
// - F2 (Promise_Coroutine.hpp:501): a closure written inside a template's instantiation is generic code of what that
//   instantiation is made of, at any depth, as well as of its own captures (T14): nothing is reported inside it; the
//   user's call of the template is judged (f_Later, f_LaterNested).
// - F8 (SocketForward.mm:660): the made-new owner proof looks only at the way from the owner's making to the use: what
//   the owner is given to after the use doesn't matter (f_MadeThenKept); its address kept before the use does
//   (f_KeptThenUsed).
// - P02 (LogLocalStore_Subscribe :77): a pimpl's `g_ActorSubscription` cleanup `[this, Key]` made last removes the
//   call's own fresh key: the closure made is no write of the unique owner (it doesn't write it); the maker writing
//   the owner after the closure was made is (f_SubscribeReset). Lines marked W must warn, C must stay clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency-void.h"
using namespace NMib::NConcurrency;
using CKeyed = TCMap<NMib::NStr::CStr, int>;

namespace NA82Generic
{
	struct CState
	{
		DMibActorEntries(Destroy) CKeyed m_Items;
	};
	template <typename t_CType>
	void fg_Opaque(t_CType &_Object);
	// A closure written in the template: what it captures (an init-capture, no parameter of the template) isn't
	// what makes it generic, but the instantiation is made of the holder.
	template <typename t_CType>
	void fg_Later(t_CType &_State)
	{
		g_Dispatch / [pState = &_State]()
			{
				fg_Opaque(*pState); // C: generic code of CState, judged at the user's call
			}
		;
	}
	template <typename t_CType>
	void fg_LaterNested(t_CType &_State)
	{
		g_Dispatch / [pState = &_State]()
			{
				g_Dispatch / [pInner = pState]()
					{
						fg_Opaque(*pInner); // C: the same, a closure in a closure
					}
				;
			}
		;
	}
	struct CApp : CPhaseActor
	{
		CState mp_State;
		void f_Later()
		{
			fg_Later(mp_State); // C: a view of mp_State given to generic code [switch R1: a holder handed on keeps its annotation]
		}
		void f_LaterNested()
		{
			fg_LaterNested(mp_State); // C: the same [switch R1: a holder handed on keeps its annotation]
		}
	};
}

namespace NA82MadeNew
{
	struct CShared
	{
		DMibActorEntries(Destroy) CKeyed m_Forwards;
	};
	NMib::NStorage::TCSharedPointer<CShared> *g_pKept;
	void fg_MadeThenKept(CKeyed &&_Forwards)
	{
		NMib::NStorage::TCSharedPointer<CShared> pShared(new CShared);
		pShared->m_Forwards = static_cast<CKeyed &&>(_Forwards); // W: a new object, nothing between its making and here [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Forwards' is declared to lose entries only in Destroy, but it is assigned here without the authority of those phases on its own object (names rule N1e)
		g_pKept = &pShared; // C: the owner of a new object, nothing on the way from its making
	}
	void fg_KeptThenUsed(CKeyed &&_Forwards)
	{
		NMib::NStorage::TCSharedPointer<CShared> pShared(new CShared);
		g_pKept = &pShared; // C: the same, at the keeping itself
		pShared->m_Forwards = static_cast<CKeyed &&>(_Forwards); // W: its address kept on the way
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Forwards' is declared to lose entries only in Destroy, but it is assigned here without the authority of those phases on its own object (names rule N1e)
	}
}

namespace NA82Subscribe
{
	template <typename t_CType>
	struct TCUniquePointer
	{
		t_CType *m_p = nullptr;
		t_CType &operator*() const { return *m_p; }
		t_CType *operator->() const { return m_p; }
		TCUniquePointer &operator=(TCUniquePointer &&);
	};
	struct CApp : CPhaseActor
	{
		struct CInternal { DMibActorEntries(Destroy, Owner) CKeyed m_Owned; };
		TCUniquePointer<CInternal> mp_pInternal;
		TCFuture<CActorSubscription> f_Subscribe()
		{
			auto &Internal = *mp_pInternal;
			auto Key = fg_RandomID(Internal.m_Owned);
			Internal.m_Owned[Key];
			int *pFound = nullptr;
			auto OnResume = co_await fg_OnResume
				(
					[&]() -> CExceptionPointer
					{
						pFound = Internal.m_Owned.f_FindEqual(Key);
						return {};
					}
				)
			;
			co_await fg_Dispatch([] {});
			co_return g_ActorSubscription / [this, Key]() -> TCFuture<void>
				{
					auto &Internal = *mp_pInternal;
					Internal.m_Owned.f_Remove(Key); // W: the call's own fresh key, the pimpl unchanged [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
					co_return {};
				}
			;
		}
		TCFuture<CActorSubscription> f_SubscribeReset()
		{
			auto Key = fg_RandomID(mp_pInternal->m_Owned);
			mp_pInternal->m_Owned[Key];
			co_await fg_Dispatch([] {});
			auto Subscription = g_ActorSubscription / [this, Key]() -> TCFuture<void>
				{
					mp_pInternal->m_Owned.f_Remove(Key); // W: the pimpl replaced below before it runs
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
					co_return {};
				}
			;
			mp_pInternal = {};
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Owned' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
			co_return fg_Move(Subscription);
		}
	};
}
