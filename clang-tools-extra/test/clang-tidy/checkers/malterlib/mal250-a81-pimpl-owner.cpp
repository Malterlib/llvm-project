// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 81 item 4 (the second real-code audit's pimpl cleanups P01 / P02): an owner's access with a body in the
// unit (`operator->` of the own object's unique owner of its pimpl) gives the owned object, as a bodiless one does:
// the owner's own code is never walked (D3), so the owner fact decides (before, its result was the owner itself and
// the fresh-key credit's collection, `This.Field(mp_pInternal).Field(m_Owned)`, no member of the own object: P01).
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
		mp_pInternal->m_Owned.f_Remove(Key); // C
		co_return 0;
	}
	// (The real-code audit's A20 AuthActor :50, seen once the owner's access gives the owned object: a `co_return`
	// of the collection is the promise's copy, T7; only what its value refers to is returned, H4.)
	TCFuture<CKeyed> f_Copy()
	{
		co_return mp_pInternal->m_Owned; // C
	}
	TCFuture<CKeyed *> f_Address()
	{
		co_return &mp_pInternal->m_Owned; // W: a pointer to it returned
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Owned' is returned here by non-const reference or pointer, so{{.*}}
	}
	TCFuture<int> f_PimplReset()
	{
		auto Key = fg_RandomID(mp_pInternal->m_Owned);
		mp_pInternal->m_Owned[Key];
		co_await fg_Dispatch([] {});
		mp_pInternal = {}; // W: replaces the pimpl
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Owned' is declared to lose entries only in Destroy, but is{{.*}}
		mp_pInternal->m_Owned.f_Remove(Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Owned' is declared to lose entries only in Destroy, but is{{.*}}
		co_return 0;
	}
};
