// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 66 items 1 and 2 (the phase rows): a callee's summary scoped by places, of whatever pointer or reference
// it returns (the second review's A4); a callee's conversions of what it is given (its conversion summary: the
// review's A10, `std::bit_cast` no longer by name); an owner's access whose body isn't here gives what the owner owns
// (the fresh-key credit by places; no credit by the written form of a const call). W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using namespace NMib::NStorage;
using CMap = TCMap<int, int>;
using CKeyed = TCMap<NStr::CStr, int>;

template <typename t_CTo, typename t_CFrom>
t_CTo fg_BitCast(t_CFrom const &_From) { return __builtin_bit_cast(t_CTo, _From); }
template <typename t_CType>
unsigned long fg_AddressBits(t_CType const *_pValue) { return reinterpret_cast<unsigned long>(_pValue); }
template <typename t_CType>
void const *fg_AddressConstVoid(t_CType const *_pValue) { return static_cast<void const *>(_pValue); }
inline unsigned long fg_Hash(CMap const *_pMap) { return fg_AddressBits(_pMap) * 31; }

struct CState
{
	DMibActorEntries(Destroy) CMap m_Items;
	DMibActorEntries(Destroy, Owner) CKeyed m_Keyed;
};
struct CPicker
{
	CState *f_Pick() const;
};

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	DMibActorEntries(Destroy) CMap mp_Other;
	DMibActorEntries(Destroy, Owner) CKeyed mp_Keyed;
	CState mp_State;
	CPicker mp_Picker;
	TCSharedPointer<CState> mp_pState;
	struct COwned
	{
		DMibActorEntries(Destroy, Owner) CKeyed m_Keyed;
	};
	TCSharedPointer<COwned> mp_pOwned;
	CPicker *mp_pPicker = nullptr;
	CState *mp_pStates = nullptr;

	// A getter to `void const *` (the review's A4 D4), also kept in a local first.
	void const *fp_Raw() const { return &mp_Items; }
	CMap const *fp_Get() const { return &mp_Items; }
	void f_D4() { static_cast<CMap *>(const_cast<void *>(fp_Raw()))->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: a pointer to no class is made here a changeable collection, which the names rule can't follow to its name (names rule N1f)
	void f_D5() { void const *pRaw = fp_Get(); static_cast<CMap *>(const_cast<void *>(pRaw))->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: a pointer to no class is made here a changeable collection, which the names rule can't follow to its name (names rule N1f)
	void f_D6() { (void)fp_Raw(); } // C

	// Conversions inside a callee with a body, of what it is given: at the call, of the argument.
	void f_X1() { CMap const *pItems = &mp_Items; (void)fg_BitCast<unsigned long>(pItems); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'mp_Items' is declared to lose entries only in Destroy, but a view of it is converted or written as bytes here by 'fg_BitCast' (names rule N1f)
	void f_X2() { (void)fg_AddressBits(&mp_Items); } // C [impl85 R3 section 10 (Decided not defects): an address given as void const * is a const view given to a declaration taking a pointer to const; W before, the coordinator confirmed]
	void f_X3() { (void)fg_AddressConstVoid(&mp_Items); } // C
	void f_X4() { (void)fg_Hash(&mp_Items); } // C [impl85 R3 section 10 (Decided not defects): an address given as void const * is a const view given to a declaration taking a pointer to const; W before, the coordinator confirmed]
	void f_X5() { (void)fg_AddressBits(&mp_State); } // C [impl85 R3 section 10 (Decided not defects): an address given as void const * is a const view given to a declaration taking a pointer to const; W before, the coordinator confirmed]
	void f_X6() { (void)fg_AddressConstVoid(&mp_State); } // C
	DMibActorPhase(Destroy) void f_X7() { (void)fg_AddressBits(&mp_Items); } // C

	// Through an owner's accesses whose bodies aren't here, written differently: one object.
	void f_K1() { auto Key = fg_RandomID(mp_pOwned->m_Keyed); (void)(*mp_pOwned).m_Keyed[Key]; mp_pOwned->m_Keyed.f_Remove(Key); } // C
	void f_K2() { auto Key = fg_RandomID(mp_pOwned.f_Get()->m_Keyed); (void)mp_pOwned->m_Keyed[Key]; mp_pOwned->m_Keyed.f_Remove(Key); } // C
	// A const picker whose body isn't here may give another object each call: no credit.
	void f_K4() { auto Key = fg_RandomID(mp_Picker.f_Pick()->m_Keyed); (void)mp_Picker.f_Pick()->m_Keyed[Key]; mp_Picker.f_Pick()->m_Keyed.f_Remove(Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'm_Keyed' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Keyed); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	// A constant offset past 0 into what a pointer points to is that element, one place (also in a closure, through a
	// base of the collection); another offset is another object.
	void f_K5() { auto Key = fg_RandomID(mp_pStates[1].m_Keyed); (void)mp_pStates[1].m_Keyed[Key]; mp_pStates[1].m_Keyed.f_Remove(Key); } // C [impl80: section 10, Owner through a pointer stepped by a known number (the lowering's offsets restored)]
	void f_K6() { auto Key = fg_RandomID(mp_pStates[1].m_Keyed); (void)mp_pStates[1].m_Keyed[Key]; mp_pStates[2].m_Keyed.f_Remove(Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'm_Keyed' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Keyed); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	void f_K7() { [this] { auto Key = fg_RandomID(mp_pStates[1].m_Keyed); (void)mp_pStates[1].m_Keyed[Key]; mp_pStates[1].m_Keyed.f_Remove(Key); }(); } // C [impl80: section 10, Owner through a pointer stepped by a known number (the lowering's offsets restored)]
	// Re-pointed between: another object.
	void f_K3(TCSharedPointer<COwned> const &_pOther) { auto Key = fg_RandomID(mp_pOwned->m_Keyed); (void)mp_pOwned->m_Keyed[Key]; mp_pOwned = _pOther; mp_pOwned->m_Keyed.f_Remove(Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: 'm_Keyed' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
// CHECK-MESSAGES: :[[@LINE-2]]:150: warning: 'm_Keyed' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Keyed); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
};
