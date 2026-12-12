// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,WALK %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,ROWS %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 68 item 1 (the second review's A6 and A9): what gives an entry, and what adds one by a key, is list data
// (EntryGivingMethods `Class::Name`, EntryAddingMethods `Class::Name=kind[,index]`; the framework's containers' are
// built in, the models' are in the lit options file). A listed container's function on neither list that gives a
// changeable reference or pointer gives a view of its representation, whatever its result's type: kept, given or
// written through, a change. The fresh-key credit's "added the entry with" is an insertion of EntryAddingMethods by the
// key at its index, in both engines. W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CE { int m_V = 0; };
namespace NA68
{
	// A listed node-stable container (TCPool by name) whose functions give references to its own scalar data.
	template <typename t_CValue>
	struct TCPool
	{
		union { int mp_Count = 0; unsigned mp_Bits; };
		struct { t_CValue *mp_pFirst = nullptr; };
		int mp_Size = 0;
		int &f_CountRef() { return mp_Size; }
		int *f_SizePtr() { return &mp_Size; }
		t_CValue **f_FirstSlot() { return &mp_pFirst; }
		t_CValue *f_Lookup(int _Key); // EntryGivingMethods
		t_CValue *f_Find(int _Key);   // on no list: what it gives is its representation
		void f_Clear();
	};
}
void fg_SetInt(int *_pValue);
struct CPoolApp : CPhaseActor
{
	DMibActorEntries(Destroy) NA68::TCPool<CE> mp_Pool;
	int *mp_pKept = nullptr;
	CE **mp_ppKept = nullptr;
	CE *mp_pEntry = nullptr;
	void f_U1() { mp_pKept = &mp_Pool.mp_Count; } // W (its representation, an anonymous union's member)
// CHECK-MESSAGES-ROWS: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but {{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-2]]:28: warning: 'mp_Pool' is declared to lose entries only in Destroy, but {{.*}}
	void f_U4() { mp_pKept = &mp_Pool.f_CountRef(); } // W (a reference to its own data: given away; the walk misses it)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but {{.*}}
	void f_U5() { fg_SetInt(mp_Pool.f_SizePtr()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but {{.*}}
	void f_U6() { mp_ppKept = mp_Pool.f_FirstSlot(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but {{.*}}
	void f_U8() { mp_pEntry = mp_Pool.f_Lookup(1); } // C (an entry kept)
	void f_U9() { mp_pEntry = mp_Pool.f_Find(1); } // W (unlisted: a view of its representation, kept)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but {{.*}}
	void f_U10() { mp_Pool.f_Lookup(1)->m_V = 1; } // C (an entry written)
};
namespace NMine
{
	// A listed container (TCMap by name) whose insertions are named otherwise: EntryAddingMethods lists them with
	// their key's parameter (f_InsertWithHint's at 1).
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		t_CValue &operator [] (t_CKey const &_Key);
		t_CValue &f_FindOrCreate(t_CKey const &_Key);
		bool f_Add(t_CKey const &_Key, t_CValue const &_Value);
		t_CValue &f_TryEmplace(t_CKey const &_Key);
		void f_InsertWithHint(void *_pHint, t_CKey const &_Key);
		t_CValue &f_InsertNamed(t_CKey const &_Key); // on no list: no insertion
		bool f_Remove(t_CKey const &_Key);
	};
}
struct CKeyApp : CPhaseActor
{
	DMibActorEntries(Destroy, Owner) NMine::TCMap<NMib::NStr::CStr, int> mp_Owned;
	// Each adds the entry with the fresh key, then removes it by that key: correct.
	void f_K1() { auto Key = fg_RandomID(mp_Owned); mp_Owned.f_FindOrCreate(Key); mp_Owned.f_Remove(Key); } // C
	void f_K2() { auto Key = fg_RandomID(mp_Owned); mp_Owned.f_Add(Key, 1); mp_Owned.f_Remove(Key); } // C
	void f_K3() { auto Key = fg_RandomID(mp_Owned); mp_Owned.f_TryEmplace(Key); mp_Owned.f_Remove(Key); } // C
	void f_K4() { auto Key = fg_RandomID(mp_Owned); mp_Owned.f_InsertWithHint(nullptr, Key); mp_Owned.f_Remove(Key); } // C
	void f_K5() { auto Key = fg_RandomID(mp_Owned); mp_Owned[Key]; mp_Owned.f_Remove(Key); } // C
	// Not added: W (the hint isn't the key; an unlisted function adds nothing).
	void f_K6() { auto Key = fg_RandomID(mp_Owned); mp_Owned.f_Remove(Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_Owned' is declared to lose entries only in Destroy and Owner, but {{.*}}
	void f_K7() { auto Key = fg_RandomID(mp_Owned); mp_Owned.f_InsertWithHint(&Key, NMib::NStr::CStr()); mp_Owned.f_Remove(Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'mp_Owned' is declared to lose entries only in Destroy and Owner, but {{.*}}
	void f_K8() { auto Key = fg_RandomID(mp_Owned); mp_Owned.f_InsertNamed(Key); mp_Owned.f_Remove(Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'mp_Owned' is declared to lose entries only in Destroy and Owner, but {{.*}}
};
