// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 80 item 4 (the ninth review's D4 and D5, the default `on`): the own-actor member's identity across the
// Owner credit (R5 (6)) ends at a write the check sees: a destructor run at a scope's end whose body writes it (a call
// with a body), and a function the lists say swaps or exchanges what it is given, given the member (a replacement,
// whatever its body). Lines marked W must warn, C must stay clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CKeyed = TCMap<NMib::NStr::CStr, int>;
using NMib::NCryptography::fg_RandomID;
namespace std { template <typename t_CType> void swap(t_CType &_A, t_CType &_B); }
struct CApp : CPhaseActor
{
	struct CImpl : CActor
	{
		DMibDelegatedActorImplementation(CApp);
		CApp *m_pSpare = nullptr;
		TCFuture<int> f_D4(CApp *_pOther);
		TCFuture<int> f_D4Reads(CApp *_pOther);
		TCFuture<int> f_D5(CApp *_pOther);
		TCFuture<int> f_D5Other(CApp *_pOther);
	};
	DMibActorEntries(Destroy, Owner) CKeyed mp_Uploads;
};
struct CSwitchAtEnd
{
	CApp::CImpl &m_Impl; CApp *m_pOther;
	~CSwitchAtEnd() { m_Impl.m_pThis = m_pOther; }
};
struct CReadAtEnd
{
	CApp::CImpl &m_Impl; CApp *m_pOther;
	~CReadAtEnd() { m_pOther = m_Impl.m_pThis; }
};
inline TCFuture<int> CApp::CImpl::f_D4(CApp *_pOther)
{
	auto ID = fg_RandomID(m_pThis->mp_Uploads);
	m_pThis->mp_Uploads[ID];
	{ CSwitchAtEnd Switch{*this, _pOther}; }
	m_pThis->mp_Uploads.f_Remove(ID); // W (the destructor re-pointed m_pThis) [impl85 R3 section 5, Q-A]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
inline TCFuture<int> CApp::CImpl::f_D4Reads(CApp *_pOther)
{
	auto ID = fg_RandomID(m_pThis->mp_Uploads);
	m_pThis->mp_Uploads[ID];
	{ CReadAtEnd Read{*this, _pOther}; }
	m_pThis->mp_Uploads.f_Remove(ID); // W [impl85 R3 section 5, Q-A: a destructor that isn't trivial of an object holding a reference that reaches m_pThis; by declaration it is f_D4's; C before]
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
inline TCFuture<int> CApp::CImpl::f_D5(CApp *_pOther)
{
	auto ID = fg_RandomID(m_pThis->mp_Uploads);
	m_pThis->mp_Uploads[ID];
	std::swap(m_pThis, _pOther);
	m_pThis->mp_Uploads.f_Remove(ID); // W (swapped: another object)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Uploads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Uploads); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	co_return 0;
}
inline TCFuture<int> CApp::CImpl::f_D5Other(CApp *_pOther)
{
	auto ID = fg_RandomID(m_pThis->mp_Uploads);
	m_pThis->mp_Uploads[ID];
	std::swap(m_pSpare, _pOther);
	m_pThis->mp_Uploads.f_Remove(ID); // C (another member swapped)
	co_return 0;
}
