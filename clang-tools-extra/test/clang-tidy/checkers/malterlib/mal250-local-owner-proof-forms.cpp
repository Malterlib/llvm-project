// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Owner's proof (section 5) in the forms the phase family showed it lost: the collection's class DERIVES from the listed
// map (the base's `operator []` and `f_Remove` are called through it: FB1, FC3), the key is made fresh INSIDE a loop's
// body (each turn's own key: FB3), the collection is reached through a pointer member of the `this` a closure that leaves
// captured (FB4), and a store through a pointer between (D21). Each clean form has its W
// counterpart: a change between, a key made outside the loop and removed in it (L13), another object's collection.
// W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<NMib::NStr::CStr, int>;
namespace NOwnerForms
{
	template <typename t_CKey>
	struct TCSet : TCMap<t_CKey, int>
	{
	};
	void fg_TakeValue(int &_Value);
	extern int *g_pKeptInt;
	extern char *g_pChar;
}
struct CApp : CActor
{
	DMibActorEntries(Destroy, Owner) NOwnerForms::TCSet<NMib::NStr::CStr> mp_Set;
	DMibActorEntries(Destroy, Owner) CMap mp_M;
	CApp *mp_pOther = nullptr;
	TCFunction<void ()> mp_fKept;

	void f_Derived() { auto K = fg_RandomID(mp_Set); (void)mp_Set[K]; (void)mp_Set.f_Remove(K); } // C: the base's operator [] adds
	void f_DerivedNot() { auto K = fg_RandomID(mp_Set); (void)mp_Set.f_Remove(K); } // W: nothing added by the key
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_Set' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_Set); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	void f_Element() { NOwnerForms::fg_TakeValue(mp_Set[NMib::NStr::CStr()]); } // C: what a base's operator [] gives is an element of the collection
	void f_LoopInside()
	{
		for (int i = 0; i < 2; ++i)
		{
			auto K = fg_RandomID(mp_M); (void)mp_M[K]; (void)mp_M.f_Remove(K); // C: each turn's own key
		}
	}
	void f_LoopOutside()
	{
		auto K = fg_RandomID(mp_M); (void)mp_M[K];
		for (int i = 0; i < 2; ++i)
			(void)mp_M.f_Remove(K); // W: the next turn removes by the key again (L13)
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_M' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_M); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	}
	// D21: a store through a pointer breaks what it can be by its declared type.
	void f_StoreInt() { auto K = fg_RandomID(mp_pOther->mp_M); (void)mp_pOther->mp_M[K]; *NOwnerForms::g_pKeptInt = 0; (void)mp_pOther->mp_M.f_Remove(K); } // C: an int can't be the pointer the collection is reached through
	void f_StoreChar() { auto K = fg_RandomID(mp_pOther->mp_M); (void)mp_pOther->mp_M[K]; *NOwnerForms::g_pChar = 0; (void)mp_pOther->mp_M.f_Remove(K); } // W: a character type breaks everything
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'mp_M' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_M); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	void f_StorePointer(CApp *_p) { auto K = fg_RandomID(mp_pOther->mp_M); (void)mp_pOther->mp_M[K]; mp_pOther = _p; (void)mp_pOther->mp_M.f_Remove(K); } // W: the pointer it is reached through is stored
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'mp_M' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_M); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	void f_ClosureOther()
	{
		mp_fKept = [this]
		{
			auto K = fg_RandomID(mp_pOther->mp_M); (void)mp_pOther->mp_M[K]; (void)mp_pOther->mp_M.f_Remove(K); // C
		};
	}
	// D23: by declared types in every context: the closure's captured pointer is a pointer to its class; a store through a
	// pointer to an unrelated type (an int) doesn't break the proof in a closure that leaves, one of the pointer's type does.
	void f_ClosureStoreInt()
	{
		mp_fKept = [this]
		{
			auto K = fg_RandomID(mp_pOther->mp_M); (void)mp_pOther->mp_M[K];
			*NOwnerForms::g_pKeptInt = 0;
			(void)mp_pOther->mp_M.f_Remove(K); // C
		};
	}
	void f_ClosureStoreChar()
	{
		mp_fKept = [this]
		{
			auto K = fg_RandomID(mp_pOther->mp_M); (void)mp_pOther->mp_M[K];
			*NOwnerForms::g_pChar = 0;
			(void)mp_pOther->mp_M.f_Remove(K); // W: a character type breaks everything
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_M' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_M); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		};
	}
	void f_ClosureStorePointer(CApp **_ppApp, CApp *_pElse)
	{
		mp_fKept = [this, _ppApp, _pElse]
		{
			auto K = fg_RandomID(mp_pOther->mp_M); (void)mp_pOther->mp_M[K];
			*_ppApp = _pElse;
			(void)mp_pOther->mp_M.f_Remove(K); // W: a store of the pointer's type
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_M' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_M); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		};
	}
	void f_ClosureChanged(CApp *_pElse)
	{
		mp_fKept = [this, _pElse]
		{
			auto K = fg_RandomID(mp_pOther->mp_M); (void)mp_pOther->mp_M[K];
			mp_pOther = _pElse;
			(void)mp_pOther->mp_M.f_Remove(K); // W: the pointer changed between
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_M' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(mp_M); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		};
	}
};
