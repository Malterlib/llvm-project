// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The phase rows (Assignment 64 item 1): `// W` must warn, `// C` must stay
// clean, each by the definition.

#include "malterlib-actor-phase.h"

namespace NMib
{
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
}
using NMib::fg_Move;

struct CEntry
{
	int m_Value = 0;
};
template <typename t_CType>
void fg_Keep(t_CType *_pValue);
// An owner (OwnerTypes: TCUniquePointer=unique).
template <typename t_CType>
struct TCUniquePointer
{
	TCUniquePointer &operator = (decltype(nullptr));
	t_CType *operator -> () const;
	t_CType &operator * () const;
};

// A const view of the collection made changeable by a cast is a view of the
// same object: what a getter returns is what the solver's summary of its body
// says it returns of its object, so whatever is done with the cast's result
// is judged as of the member itself (moved out, made an iterator of, its
// address kept).
struct CGetters : CDistributedAppActor
{
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
	TCMap<int, CEntry> const &fp_Items() const { return mp_Items; }
	TCMap<int, CEntry> const *fp_Pointer() const { return &mp_Items; }
	TCMap<int, CEntry> const &fp_Alias() const
	{
		auto const &Alias = mp_Items;
		return Alias;
	}
	// A getter with no body here: what it gives is somewhere in its object.
	TCMap<int, CEntry> const &fp_Bodiless() const;
	void f_MoveOut()
	{
		auto Taken = fg_Move(const_cast<TCMap<int, CEntry> &>(fp_Items())); // W
		// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		(void)Taken;
	}
	void f_Iterator()
	{
		auto It = const_cast<TCMap<int, CEntry> &>(fp_Alias()).f_GetIterator(); // W [switch R3 section 10]
		// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		It.f_Remove(); // C [impl80 (b): the statement before is reported, the const cast away from what no followed name reaches (section 10)]
	}
	void f_Kept()
	{
		fg_Keep(const_cast<TCMap<int, CEntry> *>(fp_Pointer())); // W
		// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	}
	void f_Read()
	{
		(void)const_cast<TCMap<int, CEntry> &>(fp_Items()).f_FindEqual(1); // W [switch R3 section 10]
		// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		(void)fp_Items().f_FindEqual(1); // C
	}
	void f_BodilessClear()
	{
		const_cast<TCMap<int, CEntry> &>(fp_Bodiless()).f_Clear(); // W
		// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	}
	void f_BodilessMoveOut()
	{
		auto Taken = fg_Move(const_cast<TCMap<int, CEntry> &>(fp_Bodiless())); // W
		// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		(void)Taken;
	}
	DMibActorPhase(Destroy) void f_Destroy()
	{
		auto Taken = fg_Move(const_cast<TCMap<int, CEntry> &>(fp_Items())); // W [switch R3 section 10]
		// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		(void)Taken;
	}
};

// The fresh-key credit needs the entry added with the key ("and added the
// entry with"): a key made fresh but never added removes nothing the call
// added. The collection compared through a base (a TCMapWithPool's
// functions are its base's), a local reference, an owner.
struct CHeld
{
	DMibActorEntries(Destroy, Owner) TCMap<CStr, CEntry> m_Owned;
};
struct CFreshAdded : CDistributedAppActor
{
	DMibActorEntries(Destroy, Owner) TCMap<CStr, CEntry> mp_Owned;
	TCUniquePointer<CHeld> mp_pHeld;
	CHeld mp_Held;
	void f_NeverAdded()
	{
		auto Key = fg_RandomID(mp_Owned);
		auto Other = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		mp_Owned.f_Remove(Other); // W
		// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	}
	void f_Added()
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Owned[Key];
		mp_Owned.f_Remove(Key); // C
	}
	void f_AddedToOther()
	{
		auto Key = fg_RandomID(mp_Owned);
		mp_Held.m_Owned[Key];
		mp_Owned.f_Remove(Key); // W
		// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	}
	CFreshAdded()
	{
		auto Key = fg_RandomID(mp_pHeld->m_Owned);
		mp_pHeld->m_Owned[Key];
		mp_pHeld->m_Owned.f_Remove(Key); // C
		auto &rHeld = *mp_pHeld;
		auto Second = fg_RandomID(rHeld.m_Owned);
		rHeld.m_Owned[Second];
		rHeld.m_Owned.f_Remove(Second); // C
	}
};
