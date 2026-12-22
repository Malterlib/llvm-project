// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 77, F5 of the real-code edit audit (the coordinator's decision): the Owner credit, a removal by the key
// the call made fresh for the collection, is proven by value flow and writes, never by the form of the capture: the
// key and the own-actor pointer captured by reference into a closure that only reads them (D1b) are read, not
// written (f_Sub6 to f_Sub8); a member that is the own actor read on the own object is the same object across
// suspensions (the decision B6 + C6: f_Sub5, f_Sub10, f_Sub12); a pointer captured by reference that the maker
// initialized once with the own actor and nothing writes after points to the own object (the documentation's
// `g_OnScopeExit / [&]` form, f_Sub4; the audit's N04). The removals in g_ActorSubscription coroutine lambdas (the
// audit's A21, A03). A key or pointer written between, by a closure or by the maker, still reports (f_Bad*). W:
// reported; C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CKeyed = TCMap<NMib::NStr::CStr, int>;
using NMib::NCryptography::fg_RandomID;
struct CApp : CPhaseActor
{
	struct CImpl : CActor
	{
		DMibDelegatedActorImplementation(CApp);
		TCFuture<int> f_Sub1();
		TCFuture<int> f_Sub2();
		TCFuture<int> f_Sub3();
		TCFuture<int> f_Sub4();
		TCFuture<int> f_Bad1();
		TCFuture<int> f_Sub5();
		TCFuture<int> f_Sub6();
		TCFuture<int> f_Sub7();
		TCFuture<int> f_Sub8();
		TCFuture<int> f_Sub9();
		TCFuture<int> f_Sub10();
		TCFuture<int> f_Sub11();
		TCFuture<int> f_Sub12();
		TCFuture<int> f_Bad2();
		TCFuture<int> f_Bad3(CApp *_pOther);
		TCFuture<int> f_Bad4(CApp *_pOther);
		TCFuture<int> f_Bad5();
	};
	DMibActorEntries(Destroy, Owner) CKeyed mp_Uploads;
	CActorSubscription mp_Kept;
};
// A21: the key made through a local copy of the own-actor pointer, removed in a g_ActorSubscription coroutine lambda.
inline TCFuture<int> CApp::CImpl::f_Sub1()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr UploadID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[UploadID];
	auto Cleanup = g_ActorSubscription / [pThis, UploadID]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(UploadID); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// A03 Changes: pThis = &This, the reference the key was made through.
inline TCFuture<int> CApp::CImpl::f_Sub2()
{
	auto &This = *m_pThis;
	NMib::NStr::CStr ID = fg_RandomID(This.mp_Uploads);
	This.mp_Uploads[ID];
	auto Handle = g_ActorSubscription / [pThis = &This, ID]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(ID); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// A03 FileTransfer: [=, pThis = m_pThis].
inline TCFuture<int> CApp::CImpl::f_Sub3()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr ID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[ID];
	auto Handle = g_ActorSubscription / [=, pThis = m_pThis]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(ID); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// N04: the documentation's form, a [&] scope guard.
inline TCFuture<int> CApp::CImpl::f_Sub4()
{
	auto pThis = m_pThis;
	auto const DeleteID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[DeleteID];
	auto RemoveDelete = g_OnScopeExit / [&] { pThis->mp_Uploads.f_Remove(DeleteID); }; // W [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
// A violation: another key removed.
inline TCFuture<int> CApp::CImpl::f_Bad1()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr ID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[ID];
	NMib::NStr::CStr Other;
	auto Handle = g_ActorSubscription / [pThis, Other]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(Other); // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// A21 in full: a suspension, then an fg_OnResume [&] lambda reading the entry, then the subscription.
inline TCFuture<int> CApp::CImpl::f_Sub5()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr UploadID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[UploadID];
	int *pUpload = nullptr;
	auto OnResume2 = co_await fg_OnResume
		(
			[&]() -> CExceptionPointer
			{
				pUpload = pThis->mp_Uploads.f_FindEqual(UploadID);
				if (!pUpload)
					return fg_MakeError("aborted");
				return {};
			}
		)
	;
	auto Cleanup = g_ActorSubscription / [pThis, UploadID]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(UploadID); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// Only the [&] capture of the key and pThis, no suspension.
inline TCFuture<int> CApp::CImpl::f_Sub6()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr UploadID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[UploadID];
	auto fRead = [&]() { (void)pThis->mp_Uploads.f_FindEqual(UploadID); };
	fRead();
	auto Cleanup = g_ActorSubscription / [pThis, UploadID]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(UploadID); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// The key by reference only.
inline TCFuture<int> CApp::CImpl::f_Sub7()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr UploadID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[UploadID];
	auto fRead = [&UploadID, pThis]() { (void)pThis->mp_Uploads.f_FindEqual(UploadID); };
	fRead();
	auto Cleanup = g_ActorSubscription / [pThis, UploadID]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(UploadID); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// pThis by reference only.
inline TCFuture<int> CApp::CImpl::f_Sub8()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr UploadID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[UploadID];
	auto fRead = [&pThis, UploadID]() { (void)pThis->mp_Uploads.f_FindEqual(UploadID); };
	fRead();
	auto Cleanup = g_ActorSubscription / [pThis, UploadID]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(UploadID); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// The [&] guard writes the key before removing: no credit.
inline TCFuture<int> CApp::CImpl::f_Bad2()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr DeleteID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[DeleteID];
	auto RemoveDelete = g_OnScopeExit / [&] { DeleteID = "x"; pThis->mp_Uploads.f_Remove(DeleteID); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
// Another closure capturing pThis by reference writes it: no credit.
inline TCFuture<int> CApp::CImpl::f_Bad3(CApp *_pOther)
{
	auto pThis = m_pThis;
	auto const DeleteID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[DeleteID];
	auto fSwitch = [&] { pThis = _pOther; };
	fSwitch();
	auto RemoveDelete = g_OnScopeExit / [&] { pThis->mp_Uploads.f_Remove(DeleteID); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
// The maker changes pThis after the guard is made: no credit.
inline TCFuture<int> CApp::CImpl::f_Bad4(CApp *_pOther)
{
	auto pThis = m_pThis;
	auto const DeleteID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[DeleteID];
	auto RemoveDelete = g_OnScopeExit / [&] { pThis->mp_Uploads.f_Remove(DeleteID); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	pThis = _pOther;
	co_return 0;
}
// An earlier closure writes the key it captured by reference: no credit for the later removal.
inline TCFuture<int> CApp::CImpl::f_Bad5()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr UploadID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[UploadID];
	auto fChange = [&] { UploadID = "x"; };
	fChange();
	auto Cleanup = g_ActorSubscription / [pThis, UploadID]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(UploadID); // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// A21 with copies in the resume closure: a suspension, then an fg_OnResume [&] lambda reading the entry, then the subscription.
inline TCFuture<int> CApp::CImpl::f_Sub9()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr UploadID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[UploadID];
	int *pUpload = nullptr;
	auto OnResume2 = co_await fg_OnResume
		(
			[pThis, UploadID, &pUpload]() -> CExceptionPointer
			{
				pUpload = pThis->mp_Uploads.f_FindEqual(UploadID);
				if (!pUpload)
					return fg_MakeError("aborted");
				return {};
			}
		)
	;
	auto Cleanup = g_ActorSubscription / [pThis, UploadID]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(UploadID); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// A suspension between the key and the subscription.
inline TCFuture<int> CApp::CImpl::f_Sub10()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr UploadID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[UploadID];
	co_await pThis->f_CheckDestroyedOnResume();
	auto Cleanup = g_ActorSubscription / [pThis, UploadID]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(UploadID); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// A suspension before the key.
inline TCFuture<int> CApp::CImpl::f_Sub11()
{
	auto pThis = m_pThis;
	co_await pThis->f_CheckDestroyedOnResume();
	NMib::NStr::CStr UploadID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[UploadID];
	auto Cleanup = g_ActorSubscription / [pThis, UploadID]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(UploadID); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
// Another suspension between.
inline TCFuture<int> CApp::CImpl::f_Sub12()
{
	auto pThis = m_pThis;
	NMib::NStr::CStr UploadID = fg_RandomID(pThis->mp_Uploads);
	pThis->mp_Uploads[UploadID];
	co_await fg_Dispatch([] {});
	auto Cleanup = g_ActorSubscription / [pThis, UploadID]() -> TCFuture<int>
		{
			pThis->mp_Uploads.f_Remove(UploadID); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
			co_return 0;
		}
	;
	co_return 0;
}
