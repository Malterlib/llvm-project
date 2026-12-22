// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 72 item 2 (the phase rows): the decision points that read a type, each pinned on both sides of its
// boundary, the invariant that makes it exact in the comment. W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using NMib::NStorage::TCSharedPointer;
using CMap = TCMap<int, int>;
struct CE { int m_V = 0; };
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
namespace NMib
{
	template <typename t_CType>
	NStorage::TCSharedPointer<t_CType> fg_Construct();
}
template <typename t_CValue>
void fg_Reset(t_CValue &_Value) { _Value = t_CValue{}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)

// NL, layoutHolds: a class no list names holds its template argument's holders only if its layout can hold one (a
// member, a base, a pointer or reference, an owner, an array, storage typed as anything); a "no" is exact (C++ layout).
namespace NL
{
	template <typename t_CValue> struct TCBagBase { t_CValue *mp_pData = nullptr; };
	template <typename t_CValue> struct TCBagDerived : TCBagBase<t_CValue> { void f_Reset(); };
	template <typename t_CValue> struct TCBagArray { t_CValue mp_Data[2]; void f_Reset(); };
	template <typename t_CValue> struct TCBagNone { int mp_Count = 0; void f_Reset(); };
	template <typename t_CValue> struct TCBagEmpty { void f_Reset(); };
	struct CApp : CPhaseActor
	{
		TCBagDerived<CState> mp_Derived;
		TCBagArray<CState> mp_Array;
		TCBagNone<CState> mp_None;
		TCBagEmpty<CState> mp_Empty;
		void f_L1() { mp_Derived.f_Reset(); } // W [impl88 D18: declared by its name or declaration, judged at the call; C before] was: C (a base holds a pointer to it) [switch R1: a holder handed on keeps its annotation]
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Reset' here without the authority of those phases on its own object (names rule N2)
		void f_L2() { mp_Array.f_Reset(); } // W [impl80 (a): a replacement by name of what holds the holder by value (an array member) ends it]
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Reset' here without the authority of those phases on its own object (names rule N2)
		void f_L3() { mp_None.f_Reset(); } // C (a number only)
		void f_L4() { mp_Empty.f_Reset(); } // C (nothing)
	};
}

// NO, the own owner (ownerOwnsOwn, madeFromNewObject): a local owner of the shared kind is the root's own only when
// made from a new object (a `new`, a call of ConstructionFunctions, a copy of such an owner).
namespace NO
{
	struct CApp : CPhaseActor
	{
		TCSharedPointer<CState> mp_pState;
		TCSharedPointer<CState> fp_Get() const;
		void f_O1() { TCSharedPointer<CState> pLocal(new CState); pLocal->m_Items.f_Clear(); } // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_O2() { auto pLocal = NMib::fg_Construct<CState>(); pLocal->m_Items.f_Clear(); } // C
		void f_O3() { auto pLocal = fp_Get(); pLocal->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_O4() { TCSharedPointer<CState> pLocal(fp_Get()); pLocal->m_Items.f_Clear(); } // W (a copy of what can't be told)
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	};
}

// NE, an entry's type (entryTypeOf): what an entry of a container designates is its element, a class first; of a
// container of owners the owner, of a container of holders the holder.
namespace NE
{
	struct CApp : CPhaseActor
	{
		TCVector<TCSharedPointer<CState>> mp_Owners;
		TCVector<CState> mp_Holders;
		TCVector<int> mp_Numbers;
		void f_E1() { fg_Reset(*mp_Owners[0]); } // C (an owner element's object) [switch R1: a holder handed on keeps its annotation]
		void f_E2() { fg_Reset(mp_Holders[0]); } // C (a holder element) [switch R1: a holder handed on keeps its annotation]
		void f_E3() { fg_Reset(mp_Numbers[0]); } // C (a number)
		void f_E4() { (void)mp_Owners[0]->m_Items; } // C (only read)
	};
}

// NT, the cast back (the Pointer row's relatedness): bytes made a pointer to the class of the object they point to, a
// base or a derived class, designate that object; any other class is a reinterpretation.
namespace NT
{
	struct CMapDerived : CMap { };
	struct COther { int m_V = 0; };
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		void const *fp_Raw() const { return &mp_Items; }
		void f_T1() { static_cast<CMap *>(const_cast<void *>(fp_Raw()))->f_Clear(); } // W (the class itself)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: a pointer to no class is made here a changeable collection, which the names rule can't follow to its name (names rule N1f)
		void f_T2() { static_cast<CMapDerived *>(const_cast<void *>(fp_Raw()))->f_Clear(); } // W (a derived class)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: a pointer to no class is made here a changeable collection, which the names rule can't follow to its name (names rule N1f)
		void f_T3() { (void)static_cast<CMap const *>(fp_Raw())->f_FindSmallestKey(); } // C (read)
		void f_T4() { (void)static_cast<COther const *>(fp_Raw())->m_V; } // C (another class, only read)
	};
}

// NB, the lists decide (bContainerDecides): what a listed container's function does to the container is the lists'
// fact; a holder given to it as another operand is given to code like any other.
namespace NB
{
	template <typename t_CValue>
	struct TCPool
	{
		void f_Clear();
		template <typename tf_COther>
		void f_ResetOther(tf_COther &_Other) { _Other = tf_COther{}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		template <typename tf_COther>
		void f_ReadOther(tf_COther const &_Other) { (void)_Other; }
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCPool<CE> mp_Pool;
		CState mp_State;
		void f_B1() { mp_Pool.f_ResetOther(mp_State); } // W [impl88 D17: an unclassified non-const function of a listed container; C before] was: C (a holder given) [switch R1: a holder handed on keeps its annotation]
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_ResetOther' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		void f_B2() { mp_Pool.f_Clear(); } // W (the lists: a removal from the pool)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_B3() { mp_Pool.f_ReadOther(mp_State); } // W [impl88 D17: an unclassified non-const function of a listed container; C before] was: C (a const view)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_ReadOther' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		DMibActorPhase(Destroy) void f_B4() { mp_Pool.f_ResetOther(mp_State); } // C (in its phase)
	};
}

// NK, constant keys (constantAt): two constant keys name one element only when they are equal values.
namespace NK
{
	using CKeyed = TCMap<NMib::NStr::CStr, int>;
	struct CNode { DMibActorEntries(Destroy, Owner) CKeyed m_Owned; };
	struct CApp : CPhaseActor
	{
		TCMap<int, CNode> mp_Nodes;
		void f_K1() { auto Key = fg_RandomID(mp_Nodes[7].m_Owned); mp_Nodes[7].m_Owned[Key]; mp_Nodes[7].m_Owned.f_Remove(Key); } // W [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_K2() { auto Key = fg_RandomID(mp_Nodes[0x10].m_Owned); mp_Nodes[16].m_Owned[Key]; mp_Nodes[0x10].m_Owned.f_Remove(Key); } // W (one value) [switch R3 section 5 and section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_K3() { auto Key = fg_RandomID(mp_Nodes[7].m_Owned); mp_Nodes[7].m_Owned[Key]; mp_Nodes[8].m_Owned.f_Remove(Key); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
		void f_K4(int _i) { auto Key = fg_RandomID(mp_Nodes[_i].m_Owned); mp_Nodes[_i].m_Owned[Key]; mp_Nodes[_i].m_Owned.f_Remove(Key); } // W (not a constant)
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Owned); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	};
}
