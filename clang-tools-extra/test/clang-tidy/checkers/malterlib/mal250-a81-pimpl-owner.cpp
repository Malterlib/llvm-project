// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// An owner's access with a body in the
// unit (`operator->` of the own object's unique owner of its pimpl) gives the owned object, as a bodiless one does:
// the owner's own code is never lowered (D3), so the owner fact decides, and the fresh-key credit's collection is a
// member of the own object.
// The unique owner read on the own object is the same object across suspensions (R5 (6), "design 1"); its own
// function that isn't const (an assignment) ends that. Lines marked W must warn, C must stay clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CKeyed = TCMap<NMib::NStr::CStr, int>;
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
	TCFuture<int> f_Pimpl()
	{
		auto Key = fg_RandomID(mp_pInternal->m_Owned);
		mp_pInternal->m_Owned[Key];
		co_await fg_Dispatch([] {});
		mp_pInternal->m_Owned.f_Remove(Key); // W [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		co_return 0;
	}
	// (The real-code audit's A20 AuthActor :50, seen once the owner's access gives the owned object: a `co_return`
	// of the collection is the promise's copy, T7; only what its value refers to is returned, H4.)
	TCFuture<CKeyed> f_Copy()
	{
		co_return mp_pInternal->m_Owned; // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_Owned' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	}
	TCFuture<CKeyed *> f_Address()
	{
		co_return &mp_pInternal->m_Owned; // W: a pointer to it returned
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_Owned' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	}
	TCFuture<int> f_PimplReset()
	{
		auto Key = fg_RandomID(mp_pInternal->m_Owned);
		mp_pInternal->m_Owned[Key];
		co_await fg_Dispatch([] {});
		mp_pInternal = {}; // W: replaces the pimpl
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Owned' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
		mp_pInternal->m_Owned.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		co_return 0;
	}
};
