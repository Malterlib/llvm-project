// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 78, R1 (the eighth review's o1.cpp): an own-actor member (`m_pThis` of a delegated implementation) is the
// same object across suspensions only: what runs while the coroutine is suspended (the `await_suspend` given the
// coroutine's handle) doesn't re-point it; every write the solver sees does, as of any pointer member: a store in the
// root (f_O1), a call whose body writes it (f_O2), a closure called in between (f_O7), the maker after the closure that
// removes was made (f_O8). Each removes by this call's fresh key from what may be ANOTHER actor's Owner collection:
// reported. The accepted shapes (a suspension between the key and the removal) are pinned in
// mal250-a77-owner-credit.cpp. W: reported; C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CKeyed = TCMap<NMib::NStr::CStr, int>;
using NMib::NCryptography::fg_RandomID;
TCFuture<int> fg_Suspend();
struct CApp : CPhaseActor
{
	struct CImpl : CActor
	{
		DMibDelegatedActorImplementation(CApp);
		CApp *m_pAlso = nullptr;
		void fp_Switch(CApp *_pOther) { m_pThis = _pOther; }
		TCFuture<int> f_O1(CApp *_pOther);
		TCFuture<int> f_O2(CApp *_pOther);
		TCFuture<int> f_O3();
		TCFuture<int> f_O4a();
		TCFuture<int> f_O4b();
		TCFuture<int> f_O5();
		TCFuture<int> f_O6();
		TCFuture<int> f_O7(CApp *_pOther);
		TCFuture<int> f_O8(CApp *_pOther);
	};
	DMibActorEntries(Destroy, Owner) CKeyed mp_Uploads;
};
// O1: the own-actor member written between the key's making and the removal (a write the solver sees).
inline TCFuture<int> CApp::CImpl::f_O1(CApp *_pOther)
{
	auto ID = fg_RandomID(m_pThis->mp_Uploads);
	m_pThis->mp_Uploads[ID];
	m_pThis = _pOther;
	m_pThis->mp_Uploads.f_Remove(ID); // W (another actor's collection by this call's key)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
// O2: the same written by a call.
inline TCFuture<int> CApp::CImpl::f_O2(CApp *_pOther)
{
	auto ID = fg_RandomID(m_pThis->mp_Uploads);
	m_pThis->mp_Uploads[ID];
	fp_Switch(_pOther);
	m_pThis->mp_Uploads.f_Remove(ID); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
// O3: a closure writes the key through a pointer to it.
inline TCFuture<int> CApp::CImpl::f_O3()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr ID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[ID];
	auto *pKey = &ID;
	auto fChange = [pKey] { *pKey = "x"; };
	fChange();
	pThis->mp_Uploads.f_Remove(ID); // W [impl85 R3 section 5, Q-A: a closure called between whose captures reach the key]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
// O4a: the key copied, the copy changed, the copy removed.
inline TCFuture<int> CApp::CImpl::f_O4a()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr ID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[ID];
	NMib::NStr::CStr ID2 = ID;
	ID2 = "x";
	pThis->mp_Uploads.f_Remove(ID2); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
// O4b: the key copied, the original changed, the copy removed.
inline TCFuture<int> CApp::CImpl::f_O4b()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr ID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[ID];
	NMib::NStr::CStr ID2 = ID;
	ID = "x";
	pThis->mp_Uploads.f_Remove(ID2); // W [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
// O5: the key captured by reference by a reading closure, written by the maker after, removed in a later closure by copy.
inline TCFuture<int> CApp::CImpl::f_O5()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr ID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[ID];
	auto fRead = [&] { (void)pThis->mp_Uploads.f_FindEqual(ID); };
	fRead();
	ID = "y";
	auto Cleanup = g_ActorSubscription / [pThis, ID]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(ID); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// O6: across a suspension through a member that is NOT the own-actor pointer.
inline TCFuture<int> CApp::CImpl::f_O6()
{
	auto ID = fg_RandomID(m_pAlso->mp_Uploads);
	m_pAlso->mp_Uploads[ID];
	co_await fg_Suspend();
	m_pAlso->mp_Uploads.f_Remove(ID); // W (m_pAlso may be another actor, or re-pointed during the suspension)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
// O7: a closure capturing this writes m_pThis, called between.
inline TCFuture<int> CApp::CImpl::f_O7(CApp *_pOther)
{
	auto ID = fg_RandomID(m_pThis->mp_Uploads);
	m_pThis->mp_Uploads[ID];
	auto fSwitch = [this, _pOther] { m_pThis = _pOther; };
	fSwitch();
	m_pThis->mp_Uploads.f_Remove(ID); // W [impl85 R3 section 5, Q-A: a closure called between whose captures reach this]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
// O8: the own-actor member written in a guard that runs at the scope's end, before the removal in a subscription that runs later.
inline TCFuture<int> CApp::CImpl::f_O8(CApp *_pOther)
{
	auto ID = fg_RandomID(m_pThis->mp_Uploads);
	m_pThis->mp_Uploads[ID];
	auto Cleanup = g_ActorSubscription / [this, ID]() -> TCFuture<int>
		{
			m_pThis->mp_Uploads.f_Remove(ID); // W (m_pThis re-pointed below before it runs)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	m_pThis = _pOther;
	co_return 0;
}

// The second real-code edit audit's F5 recurrence (A21 CommandLineClient.cpp:201 / :451): the key is also captured by a
// `[&]` rollback guard whose body only removes by it: a listed container's own function given the key doesn't change it
// (the lists' trust, as in the fresh-key index), so the guard doesn't write the key and the cleanup's removal by the
// call's own key is credited (f_O9). A guard that writes the key: reported (f_O10).
struct CApp2 : CPhaseActor
{
	DMibActorEntries(Destroy, Owner) CKeyed mp_Subscriptions;
	TCFuture<int> f_O9()
	{
		auto ID = fg_RandomID(mp_Subscriptions);
		auto Rollback = g_OnScopeExit / [&] { mp_Subscriptions.f_RemoveKey(ID); }; // W (the real TCMap::f_Remove takes a forwarding reference) [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Subscriptions' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_RemoveKey' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Subscriptions); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		mp_Subscriptions[ID];
		auto Cleanup = g_ActorSubscription / [this, ID]() -> TCFuture<int>
			{
				mp_Subscriptions.f_Remove(ID); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Subscriptions' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Subscriptions); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
				co_return 0;
			}
		;
		co_return 0;
	}
	TCFuture<int> f_O10()
	{
		auto ID = fg_RandomID(mp_Subscriptions);
		auto Rollback = g_OnScopeExit / [&] { ID = "x"; mp_Subscriptions.f_Remove(ID); }; // W (another key)
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_Subscriptions' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Subscriptions); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		mp_Subscriptions[ID];
		auto Cleanup = g_ActorSubscription / [this, ID]() -> TCFuture<int>
			{
				mp_Subscriptions.f_Remove(ID); // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Subscriptions' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Subscriptions); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
				co_return 0;
			}
		;
		co_return 0;
	}
};
