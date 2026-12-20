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
struct CApp : CPhaseActor
{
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
};
