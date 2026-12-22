// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// D24: a closure called in place is given the maker's own object when every call gives it `this` or what `this` holds by
// value, and what a unique owner member of `this` gives by its accesses (`*`, `->`, `f_Get()` of OwnerAccessMethods) is the
// own object too (D13): `fReset(*mp_pH.f_Get())` in a function of the phases is clean, outside them it is reported, and what
// another object's owner gives, or an accessor no list names, is any object. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<NMib::NStr::CStr, int>;
namespace NOwnerAccessInPlace
{
	template <typename t_CType>
	struct TCUniquePointer
	{
		t_CType *mp_pObject = nullptr;
		t_CType *operator -> () const;
		t_CType &operator * () const;
		t_CType *f_Get() const;
		t_CType *f_GetFallback() const;
	};
}
struct CHolder
{
	DMibActorEntries(Destroy) CMap m_M;
};
struct COwned
{
	DMibActorEntries(Destroy, Owner) CMap m_M;
};
struct CApp : CPhaseActor
{
	NOwnerAccessInPlace::TCUniquePointer<COwned> mp_pOwned;
	NOwnerAccessInPlace::TCUniquePointer<COwned> mp_pOwned2;
	TCFunction<void ()> mp_fKept;
	NOwnerAccessInPlace::TCUniquePointer<CHolder> mp_pH;
	CApp *mp_pOther = nullptr;
	DMibActorPhase(Destroy) void fp_Get() { auto fReset = [](auto &_V) { _V = {}; }; fReset(*mp_pH.f_Get()); } // C
	DMibActorPhase(Destroy) void fp_Arrow() { auto fReset = [](auto &_V) { _V = {}; }; fReset(*mp_pH.operator -> ()); } // C
	DMibActorPhase(Destroy) void fp_Star() { auto fReset = [](auto &_V) { _V = {}; }; fReset(*mp_pH); } // C
	DMibActorPhase(Destroy) void fp_Typed() { auto fReset = [](CHolder &_V) { _V = {}; }; fReset(*mp_pH.f_Get()); } // C
	void f_Outside() { auto fReset = [](auto &_V) { _V = {}; }; fReset(*mp_pH.f_Get()); } // W: outside the phases
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	DMibActorPhase(Destroy) void fp_Other() { auto fReset = [](auto &_V) { _V = {}; }; fReset(*mp_pOther->mp_pH.f_Get()); } // W: another object's
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	DMibActorPhase(Destroy) void fp_Fallback() { auto fReset = [](auto &_V) { _V = {}; }; fReset(*mp_pH.f_GetFallback()); } // W: an accessor no list names
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	// The Owner proof (N5) through a unique owner member of the captured `this`, in a closure that leaves: the owner
	// member is read from the same captured pointer and nothing between changes it by declared types.
	void f_LeavesArrow()
	{
		mp_fKept = [this]
		{
			auto K = fg_RandomID(mp_pOwned->m_M); (void)mp_pOwned->m_M[K]; (void)mp_pOwned->m_M.f_Remove(K); // C
		};
	}
	void f_LeavesGet()
	{
		mp_fKept = [this]
		{
			auto K = fg_RandomID(mp_pOwned.f_Get()->m_M); (void)mp_pOwned.f_Get()->m_M[K]; (void)mp_pOwned.f_Get()->m_M.f_Remove(K); // C
		};
	}
	void f_LeavesStar()
	{
		mp_fKept = [this]
		{
			auto K = fg_RandomID(mp_pOwned->m_M); (void)(*mp_pOwned).m_M[K]; (void)mp_pOwned->m_M.f_Remove(K); // C
		};
	}
	void f_LeavesReset()
	{
		mp_fKept = [this]
		{
			auto K = fg_RandomID(mp_pOwned->m_M); (void)mp_pOwned->m_M[K];
			mp_pOwned = {}; // W: the owner's reset ends what it owns (N2)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
			(void)mp_pOwned->m_M.f_Remove(K); // W: the owner is replaced between
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'm_M' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_M); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		};
	}
	void f_LeavesOther()
	{
		mp_fKept = [this]
		{
			auto K = fg_RandomID(mp_pOwned->m_M); (void)mp_pOwned->m_M[K]; (void)mp_pOwned2->m_M.f_Remove(K); // W: another owner's collection
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_M' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_M); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		};
	}
	// D24 in a default member initializer: it is the constructors' code, so the own object has authority there.
	int mp_Init = [this]
	{
		{ auto fReset = [](auto &_V) { _V = {}; }; fReset(*mp_pH.f_Get()); } // C
		return 0;
	}();
};
